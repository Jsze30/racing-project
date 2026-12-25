//! A private room for up to eight Macs. One player hosts and everyone else connects to
//! that Mac, which forwards between them. The six characters of the code are the only
//! thing players exchange: they give the host its address and prove who was invited.
//!
//! Connections are disposable. Each side numbers its letters, the reliable messages, and
//! keeps them until the other has them. After an outage a friend connects again, takes
//! its old seat and both sides carry on from the first letter that is missing.
use std::{
    any::Any,
    collections::VecDeque,
    sync::{Arc, Mutex, MutexGuard, mpsc as blocking},
    thread,
    time::{Duration, Instant},
};

use argon2::{Algorithm, Argon2, Params, Version};
use bytes::Bytes;
use iroh::{
    Endpoint, EndpointId, NetReportConfig, RelayMode, SecretKey, Watcher,
    address_lookup::{PkarrPublisher, PkarrResolver},
    endpoint::{
        Connection, ConnectionError, Controller, ControllerFactory, Incoming, QuicTransportConfig,
        RecvStream, SendStream, VarInt, presets,
    },
};
use iroh_mdns_address_lookup::MdnsAddressLookup;
use tokio::{
    sync::{Notify, mpsc, oneshot},
    task::JoinSet,
    time::{sleep, sleep_until, timeout},
};

// Raise this whenever the frames below change. The game brings its own number for its
// messages. The code derivation, the ALPN and the start of a greeting must never change,
// or an outdated game reports a missing room instead.
const VERSION: u16 = 1;
const ALPN: &[u8] = b"nightspan/room";
const SALT: &[u8] = b"nightspan/room/code";
// No 0 O, 1 I L, 2 Z, 5 S or B, which are easily misread.
const ALPHABET: &[u8; 26] = b"346789ACDEFGHJKMNPQRTUVWXY";

const PLAYERS: usize = 8;
const EVERYONE: u8 = 255;
const CONTROL: u8 = 254;
const UNKNOWN: u16 = u16::MAX;
const MAX_DATAGRAM: usize = 1100;
const MAX_LETTER: usize = 16 * 1024;

const ONLINE_TIMEOUT: Duration = Duration::from_secs(5);
const CONNECT_ATTEMPTS: usize = 3;
const CONNECT_TIMEOUT: Duration = Duration::from_secs(4);
const GREETING_TIMEOUT: Duration = Duration::from_secs(8);
const JOIN_TIMEOUT: Duration = Duration::from_secs(20);
const IDLE_TIMEOUT: Duration = Duration::from_secs(15);
// The host's connection to its relay takes up to 16 seconds to come back after an outage.
const PATIENCE: Duration = Duration::from_secs(30);
const STALL: Duration = Duration::from_secs(3);
const SILENCE: Duration = Duration::from_secs(2);
const BEAT: Duration = Duration::from_millis(500);
const CLOSE_TIMEOUT: Duration = Duration::from_millis(300);
// About a minute of beats.
const CLOCK_SAMPLES: usize = 128;

// What one player may send. A game sends about 30 datagrams a second.
const DATAGRAMS_PER_SECOND: u32 = 120;
const BYTES_PER_SECOND: f64 = 64.0 * 1024.0;
// Added to each letter, for about 40 small ones a second. The game reads 20, and a flood
// would grow everyone's log until the host takes friends who only lag a little for gone.
const LETTER_COST: usize = 1536;
// Everyone gets a letter whenever somebody joins or leaves.
const ARRIVAL: Duration = Duration::from_millis(100);
// The public relay slows a Mac down beyond about 45 KB a second, and everything arrives
// seconds late. Friends who can only be reached that way get fewer datagrams instead.
const RELAY_BYTES_PER_SECOND: f64 = 32.0 * 1024.0;
const MAX_WAITING_DATAGRAMS: usize = 32;
const MAX_WAITING_BYTES: usize = 256 * 1024;
const QUEUE: usize = 256;
const MAX_UNCONFIRMED: usize = 1024;

const LEFT: VarInt = VarInt::from_u32(1);
const FULL: VarInt = VarInt::from_u32(2);
const OUTDATED: VarInt = VarInt::from_u32(3);
const DENIED: VarInt = VarInt::from_u32(4);
const BROKEN: VarInt = VarInt::from_u32(5);
const MOVED: VarInt = VarInt::from_u32(6);

#[repr(u8)]
#[derive(Clone, Copy, PartialEq)]
enum Phase {
    Starting,
    Open,
    Joining,
    Joined,
    NotFound,
    Full,
    Outdated,
    Lost,
    NoNetwork,
    Failed,
}

#[repr(C)]
pub struct RoomStatus {
    clock: f64,
    ping_ms: [u16; PLAYERS],
    phase: u8,
    me: u8,
    members: u8,
    direct: u8,
    code: [u8; 6],
}

/// The host's clock as seen from this Mac.
struct Clock {
    start: Instant,
    /// When recent exchanges started, and how long each way seemed to take by both clocks.
    samples: VecDeque<(f64, f64, f64)>,
    offset: f64,
    polled: f64,
}

impl Clock {
    fn local(&self) -> f64 {
        self.start.elapsed().as_secs_f64()
    }

    /// The quickest trip to the host and back. They need not belong to the same exchange,
    /// so a delay in one direction hardly shows. Two clocks drift apart a little.
    fn quickest(&self) -> (f64, f64) {
        let now = self.local();
        let least = f64::INFINITY;
        self.samples.iter().fold((least, least), |(to, from), s| {
            let drift = (now - s.0) * 5e-5;
            (to.min(s.1 + drift), from.min(s.2 + drift))
        })
    }

    fn best(&self) -> f64 {
        let (to, from) = self.quickest();
        if self.samples.is_empty() {
            0.0
        } else {
            (to - from) / 2.0
        }
    }

    fn sample(&mut self, sent: f64, host: f64) {
        let now = self.local();
        if now < sent {
            return;
        }
        if self.samples.len() == CLOCK_SAMPLES {
            self.samples.pop_front();
        }
        self.samples.push_back((sent, host - sent, now - host));
        // A round trip below zero means that one of the clocks stood still while its Mac slept.
        let (to, from) = self.quickest();
        if to + from < -0.001 {
            self.samples.drain(..self.samples.len() - 1);
        }
    }

    /// Never runs backwards: corrections always stay slower than time itself.
    fn read(&mut self) -> f64 {
        let now = self.local();
        let passed = now - self.polled;
        self.polled = now;
        let error = self.best() - self.offset;
        self.offset += match error {
            0.25.. => error,
            ..-0.25 => -passed / 2.0,
            _ => error.clamp(-passed / 50.0, passed / 50.0),
        };
        now + self.offset
    }
}

/// Spreads what one player sends over time.
#[derive(Clone, Copy)]
struct Pace(Instant);

impl Pace {
    fn ahead(&self) -> Duration {
        self.0.saturating_duration_since(Instant::now())
    }

    fn charge(&mut self, cost: Duration) {
        self.0 = self.0.max(Instant::now()) + cost;
    }
}

/// Sends on after losses and silence. Each loss on a bad Wi-Fi would otherwise shrink what
/// may be under way, until the states of a race wait for seconds. The game sends little and
/// at a steady rate, and an old state is worth nothing.
#[derive(Clone, Debug)]
struct Steady;

impl Controller for Steady {
    fn on_congestion_event(&mut self, _: Instant, _: Instant, _: bool, _: bool, _: u64, _: u64) {}
    fn on_mtu_update(&mut self, _: u16) {}
    fn window(&self) -> u64 {
        256 * 1024
    }
    fn initial_window(&self) -> u64 {
        self.window()
    }
    fn clone_box(&self) -> Box<dyn Controller> {
        Box::new(self.clone())
    }
    fn into_any(self: Box<Self>) -> Box<dyn Any> {
        self
    }
}

impl ControllerFactory for Steady {
    fn build(self: Arc<Self>, _: Instant, _: u16) -> Box<dyn Controller> {
        Box::new(Steady)
    }
}

type Token = [u8; 16];

/// The other end, which outlives any single connection to it.
struct Link {
    token: Token,
    connection: Option<Connection>,
    /// Letters the other side has not confirmed, and how many it has.
    log: VecDeque<Bytes>,
    confirmed: u64,
    received: u64,
    written: Arc<Notify>,
    heard: Instant,
    /// When letters last moved in each direction.
    incoming: Instant,
    outgoing: Instant,
    /// One per sender, for a friend behind the relay.
    paces: [Pace; PLAYERS],
}

impl Link {
    fn new(token: Token) -> Self {
        let now = Instant::now();
        Link {
            token,
            connection: None,
            log: VecDeque::new(),
            confirmed: 0,
            received: 0,
            written: Arc::default(),
            heard: now,
            incoming: now,
            outgoing: now,
            paces: [Pace(now); PLAYERS],
        }
    }

    fn attach(&mut self, connection: &Connection) {
        if let Some(old) = self.connection.replace(connection.clone()) {
            old.close(MOVED, b"");
        }
        self.written = Arc::default();
        let now = Instant::now();
        (self.heard, self.incoming, self.outgoing) = (now, now, now);
    }

    fn is(&self, connection: &Connection) -> bool {
        let current = self.connection.as_ref();
        current.is_some_and(|c| c.stable_id() == connection.stable_id())
    }

    fn post(&mut self, reliable: bool, frame: Bytes) {
        if reliable {
            if self.log.is_empty() {
                self.outgoing = Instant::now();
            }
            self.log.push_back(frame);
            self.written.notify_one();
        } else if let Some(connection) = &self.connection {
            // A full buffer drops its oldest datagrams.
            let _ = connection.send_datagram(frame);
        }
    }

    fn confirm(&mut self, count: u64) {
        let new = count
            .saturating_sub(self.confirmed)
            .min(self.log.len() as u64);
        if new > 0 {
            self.log.drain(..new as usize);
            self.confirmed += new;
            self.outgoing = Instant::now();
        }
    }

    fn healthy(&self) -> bool {
        self.connection.is_some()
            && self.heard.elapsed() < SILENCE
            && self.incoming.elapsed() < STALL
            && (self.log.is_empty() || self.outgoing.elapsed() < STALL)
    }

    fn gone(&self) -> bool {
        self.heard.elapsed() > PATIENCE || self.log.len() > MAX_UNCONFIRMED
    }

    fn measure(&self) -> (u16, bool) {
        let paths = self.connection.as_ref().map(Connection::paths);
        match paths.iter().flatten().find(|p| p.is_selected()) {
            Some(path) if self.heard.elapsed() < SILENCE => {
                let ping = path.rtt().as_millis().min(UNKNOWN as u128 - 1);
                (ping as u16, path.is_ip())
            }
            _ => (UNKNOWN, false),
        }
    }
}

/// The first byte of a frame is a player: the receiver on the way to the host, and
/// the sender everywhere else.
struct Letter {
    reliable: bool,
    frame: Bytes,
}

struct State {
    phase: Phase,
    code: [u8; 6],
    me: u8,
    members: u8,
    direct: u8,
    ping: [u16; PLAYERS],
    clock: Clock,
    endpoint: Option<Endpoint>,
    /// One per friend on the host. Friends only have the host.
    links: [Option<Link>; PLAYERS],
    relay: Pace,
    /// One per sender and one for joining, so that connecting again brings no new allowance.
    letters: [Pace; PLAYERS],
    arrivals: Pace,
    inbox: VecDeque<Letter>,
    waiting: [usize; PLAYERS],
}

impl State {
    fn has(&self, player: usize) -> bool {
        player < PLAYERS && self.members & 1 << player != 0
    }

    fn keep(&mut self, from: usize, reliable: bool, frame: Bytes) {
        if reliable {
            self.waiting[from] += frame.len() + 64;
        } else {
            let stale = |l: &Letter| !l.reliable && l.frame[0] as usize == from;
            if self.inbox.iter().filter(|l| stale(l)).count() >= MAX_WAITING_DATAGRAMS {
                let oldest = self.inbox.iter().position(stale);
                oldest.map(|i| self.inbox.remove(i));
            }
        }
        self.inbox.push_back(Letter { reliable, frame });
    }

    /// Pass on a frame addressed to one player or everyone.
    fn route(&mut self, from: usize, reliable: bool, frame: Bytes) {
        if self.me != 0 {
            if let Some(host) = &mut self.links[0] {
                host.post(reliable, frame);
            }
            return;
        }
        let to = frame[0];
        let mut signed = Vec::from(frame);
        signed[0] = from as u8;
        let signed = Bytes::from(signed);
        let relayed = (self.members & !self.direct).count_ones();
        let streams = relayed * (self.members.count_ones() - 1);
        let cost = Duration::from_secs_f64((signed.len() + 120) as f64 / RELAY_BYTES_PER_SECOND);
        let share = cost * streams;
        for player in 0..PLAYERS {
            if player == from || (to != EVERYONE && to as usize != player) {
                continue;
            }
            if player == 0 {
                self.keep(from, reliable, signed.clone());
            } else if let Some(link) = &mut self.links[player] {
                if self.direct & 1 << player == 0 {
                    // Letters go first. Datagrams share what is left.
                    if reliable {
                        // A flood of them must not hold datagrams back long after it ends.
                        if self.relay.ahead() < Duration::from_secs(1) {
                            self.relay.charge(cost);
                        }
                    } else if link.paces[from].ahead() >= share || self.relay.ahead() > BEAT / 10 {
                        continue;
                    } else {
                        link.paces[from].charge(share);
                    }
                }
                link.post(reliable, signed.clone());
            }
        }
    }

    /// Tell every friend who is here and how well the host reaches them.
    fn announce(&mut self) {
        (self.members, self.direct, self.ping[0]) = (1, 1, 0);
        for player in 1..PLAYERS {
            let link = self.links[player].as_ref();
            let (ping, direct) = link.map_or((UNKNOWN, false), Link::measure);
            self.ping[player] = ping;
            self.members |= (link.is_some() as u8) << player;
            self.direct |= (direct as u8) << player;
        }
        let mut roster = vec![CONTROL, 0, self.members, self.direct];
        roster.extend(self.ping.iter().flat_map(|p| p.to_le_bytes()));
        for (player, link) in self.links.iter_mut().enumerate() {
            if let Some(link) = link {
                roster[1] = player as u8;
                link.post(true, Bytes::copy_from_slice(&roster));
            }
        }
    }

    /// A friend's side of the roster: every other friend is one more hop away.
    fn enrol(&mut self, roster: &[u8; 20]) -> bool {
        let [_, me, members, direct, pings @ ..] = roster;
        if !(1..PLAYERS as u8).contains(me) || members & (1 | 1 << me) != 1 | 1 << me {
            return false;
        }
        let (ping, near) = self.links[0]
            .as_ref()
            .map_or((UNKNOWN, false), Link::measure);
        self.me = *me;
        self.members = *members;
        self.direct = if near { *direct } else { 0 } | 1 << me;
        for (player, hop) in pings.as_chunks::<2>().0.iter().enumerate() {
            let hop = u16::from_le_bytes(*hop);
            self.ping[player] = match hop {
                _ if player == *me as usize => 0,
                UNKNOWN => UNKNOWN,
                _ => hop.saturating_add(ping),
            };
        }
        true
    }

    /// Returns false when the sender does not follow the protocol or has moved on.
    fn receive(
        &mut self,
        peer: usize,
        connection: &Connection,
        reliable: bool,
        frame: Bytes,
    ) -> bool {
        let now = self.clock.local().to_le_bytes();
        let Some(link) = self.links[peer].as_mut().filter(|l| l.is(connection)) else {
            return false;
        };
        link.heard = Instant::now();
        if reliable {
            link.incoming = link.heard;
            link.received += 1;
        }
        let hosting = peer != 0;
        if frame[0] == CONTROL {
            let word = |i: usize| frame[i..i + 8].try_into().unwrap();
            match (hosting, reliable, frame.len()) {
                (true, false, 17) => {
                    link.confirm(u64::from_le_bytes(word(9)));
                    let received = link.received.to_le_bytes();
                    link.post(false, [&frame[..9], &now, &received].concat().into());
                    true
                }
                (false, false, 25) => {
                    link.confirm(u64::from_le_bytes(word(17)));
                    let times = [word(1), word(9)].map(f64::from_le_bytes);
                    let valid = times.iter().all(|t| (0.0..1e9).contains(t));
                    if valid {
                        self.clock.sample(times[0], times[1]);
                    }
                    valid
                }
                (false, true, 20) => self.enrol(frame[..].try_into().unwrap()),
                _ => false,
            }
        } else {
            let limit = if reliable { MAX_LETTER } else { MAX_DATAGRAM };
            if !(2..=limit + 1).contains(&frame.len()) {
                return false;
            }
            if hosting {
                self.route(peer, reliable, frame);
            } else if self.has(frame[0] as usize) && frame[0] != self.me {
                self.keep(frame[0] as usize, reliable, frame);
            }
            true
        }
    }
}

#[derive(Clone)]
struct Shared(Arc<Mutex<State>>);

impl Shared {
    fn lock(&self) -> MutexGuard<'_, State> {
        self.0.lock().unwrap_or_else(|e| e.into_inner())
    }
}

pub struct Room {
    shared: Shared,
    outbox: mpsc::Sender<Letter>,
    stop: oneshot::Sender<()>,
    done: blocking::Receiver<()>,
}

// Slow on purpose. Whoever learns the public half of the host's key, which the relay and
// the lookup service do, needs years of computing to find the code behind it.
fn derive(code: &[u8; 6]) -> (SecretKey, [u8; 32]) {
    let mut output = [0; 64];
    let params = Params::new(16 * 1024, 28, 1, Some(64)).unwrap();
    Argon2::new(Algorithm::Argon2id, Version::V0x13, params)
        .hash_password_into(code, SALT, &mut output)
        .unwrap();
    let (key, proof) = output.split_at(32);
    (
        SecretKey::from_bytes(key.try_into().unwrap()),
        proof.try_into().unwrap(),
    )
}

fn new_code() -> Option<[u8; 6]> {
    let mut code = [0; 6];
    for letter in &mut code {
        // Redraw the few values that would favour the start of the alphabet.
        let mut byte = [u8::MAX];
        while byte[0] >= 234 {
            getrandom::fill(&mut byte).ok()?;
        }
        *letter = ALPHABET[byte[0] as usize % ALPHABET.len()];
    }
    Some(code)
}

// Only the host is ever published, and only as its relay. Friends look it up over HTTPS.
async fn bind(host: Option<SecretKey>) -> Option<Endpoint> {
    let transport = QuicTransportConfig::builder()
        .max_idle_timeout(Some(IDLE_TIMEOUT.try_into().ok()?))
        .max_concurrent_bidi_streams(1u32.into())
        .max_concurrent_uni_streams(0u32.into())
        .stream_receive_window((64 * 1024u32).into())
        .receive_window((128 * 1024u32).into())
        .send_window(256 * 1024)
        .datagram_receive_buffer_size(Some(64 * 1024))
        .datagram_send_buffer_size(8 * 1024)
        .congestion_controller_factory(Arc::new(Steady))
        .build();
    let mut report = NetReportConfig::default();
    report.captive_portal_check = false;
    let builder = Endpoint::builder(presets::Minimal)
        .relay_mode(RelayMode::Default)
        .net_report_config(report)
        .transport_config(transport);
    let hosting = host.is_some();
    let builder = match host {
        Some(key) => builder
            .secret_key(key)
            .alpns(vec![ALPN.to_vec()])
            .address_lookup(PkarrPublisher::n0_dns()),
        None => builder.address_lookup(PkarrResolver::n0_dns()),
    };
    let endpoint = builder.bind().await.ok()?;
    // Finds a host on the same network without the internet. Optional, as it fails
    // where the player has not allowed local network access.
    let nearby = MdnsAddressLookup::builder()
        .service_name("nightspan")
        .advertise(hosting)
        .build(endpoint.id());
    if let (Ok(nearby), Ok(lookup)) = (nearby, endpoint.address_lookup()) {
        lookup.add(nearby);
    }
    Some(endpoint)
}

async fn read(stream: &mut RecvStream) -> Option<Bytes> {
    let mut size = [0; 2];
    stream.read_exact(&mut size).await.ok()?;
    let size = u16::from_le_bytes(size) as usize;
    if !(2..=MAX_LETTER + 1).contains(&size) {
        return None;
    }
    let mut frame = vec![0; size];
    stream.read_exact(&mut frame).await.ok()?;
    Some(frame.into())
}

/// Carry both kinds of message until the connection ends or the other side breaks the
/// protocol. The other side already has the first letters.
async fn talk(
    shared: &Shared,
    peer: usize,
    connection: &Connection,
    (mut send, mut recv): (SendStream, RecvStream),
    mut next: u64,
) {
    // Frames of the host itself count towards player 0.
    let sender = |frame: &Bytes| match frame.first() {
        Some(&from) if peer == 0 && from != CONTROL => from as usize,
        _ => peer,
    };
    let write = async {
        loop {
            let (frame, written) = {
                let state = shared.lock();
                let Some(link) = state.links[peer].as_ref().filter(|l| l.is(connection)) else {
                    break;
                };
                let Some(index) = next.checked_sub(link.confirmed) else {
                    break;
                };
                (link.log.get(index as usize).cloned(), link.written.clone())
            };
            let Some(frame) = frame else {
                written.notified().await;
                continue;
            };
            let packet = [&(frame.len() as u16).to_le_bytes(), &frame[..]].concat();
            if send.write_all(&packet).await.is_err() {
                break;
            }
            next += 1;
        }
    };
    let read_letters = async {
        while let Some(frame) = read(&mut recv).await {
            let from = sender(&frame);
            if from >= PLAYERS {
                break;
            }
            let ahead = shared.lock().letters[from].ahead();
            sleep(ahead.saturating_sub(Duration::from_secs(1))).await;
            let extra = if frame[0] == CONTROL { 0 } else { LETTER_COST };
            let cost = (frame.len() + extra) as f64 / BYTES_PER_SECOND;
            {
                let mut state = shared.lock();
                state.letters[from].charge(Duration::from_secs_f64(cost));
                if !state.receive(peer, connection, true, frame) {
                    break;
                }
            }
            // The stream itself holds the sender back while the game is busy.
            while shared.lock().waiting[from] > MAX_WAITING_BYTES {
                sleep(Duration::from_millis(20)).await;
            }
        }
    };
    let read_datagrams = async {
        let mut paces = [Pace(Instant::now()); PLAYERS];
        while let Ok(frame) = connection.read_datagram().await {
            let Some(pace) = paces.get_mut(sender(&frame)) else {
                break;
            };
            if pace.ahead() > Duration::from_millis(500) {
                continue;
            }
            pace.charge(Duration::from_secs(1) / DATAGRAMS_PER_SECOND);
            if frame.is_empty() || !shared.lock().receive(peer, connection, false, frame) {
                break;
            }
        }
    };
    tokio::select! {
        _ = write => {}
        _ = read_letters => {}
        _ = read_datagrams => {}
    }
}

/// Protocol version, game version and the proof that the player knows the code. What
/// follows is the player's token and how many letters it has.
type Greeting = [u8; 38];

/// The code with which the other side ended the connection, if it did.
fn farewell(connection: &Connection) -> Option<VarInt> {
    match connection.close_reason() {
        Some(ConnectionError::ApplicationClosed(reason)) => Some(reason.error_code),
        _ => None,
    }
}

async fn welcome(shared: Shared, incoming: Incoming, greeting: Greeting) {
    let arrival = timeout(GREETING_TIMEOUT, async {
        let connection = incoming.await.ok()?;
        let (send, mut recv) = connection.accept_bi().await.ok()?;
        let mut hello: Greeting = [0; 38];
        recv.read_exact(&mut hello).await.ok()?;
        let (version, proof) = hello.split_at(6);
        let differs = proof
            .iter()
            .zip(&greeting[6..])
            .fold(0, |d, (a, b)| d | (a ^ b))
            != 0;
        if differs || version != &greeting[..6] {
            connection.close(if differs { DENIED } else { OUTDATED }, b"");
            return None;
        }
        let (mut token, mut count) = ([0; 16], [0; 8]);
        recv.read_exact(&mut token).await.ok()?;
        recv.read_exact(&mut count).await.ok()?;
        Some((connection, send, recv, token, u64::from_le_bytes(count)))
    });
    let Ok(Some((connection, mut send, recv, token, count))) = arrival.await else {
        return;
    };
    let wait = {
        let mut state = shared.lock();
        let wait = state.arrivals.ahead();
        state.arrivals.charge(ARRIVAL);
        wait
    };
    sleep(wait).await;
    let seat = {
        let mut state = shared.lock();
        let links = &state.links;
        let old = (1..PLAYERS).find(|p| links[*p].as_ref().is_some_and(|l| l.token == token));
        let free = (1..PLAYERS).find(|p| links[*p].is_none());
        match old.or(free) {
            None => Err(FULL),
            Some(player) => {
                let link = state.links[player].get_or_insert_with(|| Link::new(token));
                // Neither more letters than were sent nor fewer than are still here.
                if (link.confirmed..=link.confirmed + link.log.len() as u64).contains(&count) {
                    link.attach(&connection);
                    let received = link.received;
                    state.announce();
                    Ok((player, received))
                } else {
                    if old.is_none() {
                        state.links[player] = None;
                    }
                    Err(LEFT)
                }
            }
        }
    };
    let (player, received) = match seat {
        Ok(seat) => seat,
        Err(refusal) => return connection.close(refusal, b""),
    };
    if send.write_all(&received.to_le_bytes()).await.is_ok() {
        talk(&shared, player, &connection, (send, recv), count).await;
    }
    let mut state = shared.lock();
    // A connection that just broke off keeps its seat for a while.
    let left = match connection.close_reason() {
        None => true,
        Some(_) => matches!(farewell(&connection), Some(LEFT | BROKEN)),
    };
    connection.close(BROKEN, b"");
    if left
        && state.links[player]
            .as_ref()
            .is_some_and(|l| l.is(&connection))
    {
        state.links[player] = None;
        state.announce();
    }
}

async fn host(shared: &Shared, code: [u8; 6], key: SecretKey, greeting: Greeting) -> Phase {
    let Some(endpoint) = bind(Some(key)).await else {
        return Phase::NoNetwork;
    };
    // Players can start passing the code on while this Mac finds its relay.
    {
        let mut state = shared.lock();
        state.code = code;
        state.endpoint = Some(endpoint.clone());
    }
    let online = timeout(ONLINE_TIMEOUT, endpoint.online()).await.is_ok();
    // Without the internet, friends on the same network can still find this Mac.
    if !online && crate::local_address().is_none() {
        return Phase::NoNetwork;
    }
    shared.lock().phase = Phase::Open;
    let mut visitors = JoinSet::new();
    let mut beat = tokio::time::interval(BEAT);
    loop {
        tokio::select! {
            incoming = endpoint.accept() => match incoming {
                // Leave room to turn a few away politely.
                Some(incoming) if visitors.len() < 2 * PLAYERS => {
                    visitors.spawn(welcome(shared.clone(), incoming, greeting));
                }
                Some(incoming) => incoming.refuse(),
                None => return Phase::Failed,
            },
            Some(_) = visitors.join_next() => {}
            _ = beat.tick() => {
                let mut state = shared.lock();
                for link in &mut state.links {
                    if let Some(gone) = link.take_if(|l| l.gone()) {
                        gone.connection.inspect(|c| c.close(BROKEN, b""));
                    }
                }
                state.announce();
            }
        }
    }
}

/// Every attempt starts afresh, as an endpoint that lost its network can take long to
/// notice that it is back.
async fn dial(host: EndpointId) -> Result<(Endpoint, Connection), Phase> {
    let next = tokio::time::Instant::now() + CONNECT_TIMEOUT;
    let mut failure = Phase::NoNetwork;
    if let Some(endpoint) = bind(None).await {
        let attempt = timeout(CONNECT_TIMEOUT, endpoint.connect(host, ALPN));
        if let Ok(Ok(connection)) = attempt.await {
            return Ok((endpoint, connection));
        }
        let relays = endpoint.home_relay_status().get();
        if relays.iter().any(|r| r.is_connected()) {
            failure = Phase::NotFound;
        }
    }
    sleep_until(next).await;
    Err(failure)
}

/// Returns why the room is over for this player, or nothing if the connection just ended.
async fn visit(shared: Shared, connection: Connection, greeting: Greeting) -> Option<Phase> {
    let conversation = async {
        let (mut send, mut recv) = connection.open_bi().await.ok()?;
        let hello = {
            let mut state = shared.lock();
            let link = state.links[0].as_mut()?;
            link.attach(&connection);
            [&greeting[..], &link.token, &link.received.to_le_bytes()].concat()
        };
        send.write_all(&hello).await.ok()?;
        let mut count = [0; 8];
        recv.read_exact(&mut count).await.ok()?;
        let count = u64::from_le_bytes(count);
        talk(&shared, 0, &connection, (send, recv), count).await;
        Some(())
    };
    conversation.await;
    let reason = farewell(&connection);
    connection.close(MOVED, b"");
    Some(match reason? {
        FULL => Phase::Full,
        OUTDATED => Phase::Outdated,
        DENIED => Phase::NotFound,
        LEFT | BROKEN => Phase::Lost,
        _ => return None,
    })
}

async fn join(shared: &Shared, host: EndpointId, greeting: Greeting) -> Phase {
    let mut token = Token::default();
    if getrandom::fill(&mut token).is_err() {
        return Phase::Failed;
    }
    shared.lock().links[0] = Some(Link::new(token));
    let mut calls = JoinSet::new();
    let mut visits = JoinSet::new();
    let mut failures = 0;
    let mut beat = tokio::time::Instant::now();
    let deadline = beat + JOIN_TIMEOUT;
    loop {
        tokio::select! {
            Some(call) = calls.join_next() => match call {
                Ok(Ok((endpoint, connection))) => {
                    visits.spawn(visit(shared.clone(), connection, greeting));
                    // The old one still says goodbye.
                    if let Some(old) = shared.lock().endpoint.replace(endpoint) {
                        tokio::spawn(async move { old.close().await });
                    }
                    // Give the visit its turn before judging the link again.
                    tokio::task::yield_now().await;
                }
                Ok(Err(failure)) => {
                    failures += 1;
                    if failures >= CONNECT_ATTEMPTS && shared.lock().phase == Phase::Joining {
                        return failure;
                    }
                }
                Err(_) => {}
            },
            Some(Ok(Some(end))) = visits.join_next() => return end,
            _ = sleep_until(beat) => {
                let mut state = shared.lock();
                // A few quick exchanges first, so that the clock is right from the start.
                if state.phase == Phase::Joining && state.me != 0 && state.clock.samples.len() >= 5 {
                    state.clock.offset = state.clock.best();
                    state.phase = Phase::Joined;
                }
                let joining = state.phase == Phase::Joining;
                if joining && beat > deadline {
                    return Phase::Failed;
                }
                let settled = state.clock.samples.len() >= CLOCK_SAMPLES / 4;
                beat += if settled { BEAT } else { BEAT / 10 };
                let now = state.clock.local().to_le_bytes();
                let me = state.me as usize;
                let link = state.links[0].as_mut().unwrap();
                if link.gone() {
                    return Phase::Lost;
                }
                let silent = link.heard.elapsed() > SILENCE;
                if me != 0 {
                    let received = link.received.to_le_bytes();
                    link.post(false, [&[CONTROL], &now[..], &received].concat().into());
                }
                if silent {
                    state.ping = [UNKNOWN; PLAYERS];
                    state.ping[me] = 0;
                }
            }
        }
        let healthy = shared.lock().links[0].as_ref().is_some_and(Link::healthy);
        if healthy {
            calls.abort_all();
        } else if calls.is_empty() {
            calls.spawn(dial(host));
        }
    }
}

async fn run(
    shared: &Shared,
    join_code: Option<[u8; 6]>,
    game: u32,
    mut stopped: oneshot::Receiver<()>,
    mut outbox: mpsc::Receiver<Letter>,
) {
    let play = async {
        let Some(code) = join_code.or_else(new_code) else {
            return Phase::Failed;
        };
        if !code.iter().all(|c| ALPHABET.contains(c)) {
            return Phase::NotFound;
        }
        let (key, proof) = derive(&code);
        let mut greeting: Greeting = [0; 38];
        greeting[..2].copy_from_slice(&VERSION.to_le_bytes());
        greeting[2..6].copy_from_slice(&game.to_le_bytes());
        greeting[6..].copy_from_slice(&proof);
        if join_code.is_some() {
            join(shared, key.public(), greeting).await
        } else {
            host(shared, code, key, greeting).await
        }
    };
    let post = async {
        while let Some(Letter { reliable, frame }) = outbox.recv().await {
            let mut state = shared.lock();
            let me = state.me as usize;
            state.route(me, reliable, frame);
        }
        std::future::pending().await
    };
    let phase = tokio::select! {
        _ = &mut stopped => Phase::Lost,
        phase = play => phase,
        phase = post => phase,
    };
    let endpoint = {
        let mut state = shared.lock();
        state.phase = phase;
        (state.members, state.direct) = (0, 0);
        for connection in state
            .links
            .iter()
            .flatten()
            .filter_map(|l| l.connection.as_ref())
        {
            connection.close(LEFT, b"");
        }
        state.endpoint.take()
    };
    if let Some(endpoint) = endpoint {
        let _ = timeout(CLOSE_TIMEOUT, endpoint.close()).await;
    }
}

/// # Safety
/// The code is null to host a new room, or six readable bytes.
/// Only games that pass the same version meet in a room.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_room_open(code: *const [u8; 6], version: u32) -> *mut Room {
    let code = unsafe { code.as_ref() }.map(|c| c.to_ascii_uppercase().try_into().unwrap());
    let shared = Shared(Arc::new(Mutex::new(State {
        phase: if code.is_some() {
            Phase::Joining
        } else {
            Phase::Starting
        },
        code: code.unwrap_or_default(),
        me: 0,
        members: 0,
        direct: 0,
        ping: [UNKNOWN; PLAYERS],
        clock: Clock {
            start: Instant::now(),
            samples: VecDeque::new(),
            offset: 0.0,
            polled: 0.0,
        },
        endpoint: None,
        links: [const { None }; PLAYERS],
        relay: Pace(Instant::now()),
        letters: [Pace(Instant::now()); PLAYERS],
        arrivals: Pace(Instant::now()),
        inbox: VecDeque::new(),
        waiting: [0; PLAYERS],
    })));
    let (outbox, outgoing) = mpsc::channel(QUEUE);
    let (stop, stopped) = oneshot::channel();
    let (finished, done) = blocking::channel();
    let channel = shared.clone();
    let worker = thread::Builder::new()
        .name("Nightspan room".into())
        .spawn(move || {
            let _finished = finished;
            let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                let Ok(runtime) = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                else {
                    return channel.lock().phase = Phase::Failed;
                };
                runtime.block_on(run(&channel, code, version, stopped, outgoing));
                runtime.shutdown_background();
            }));
            let mut state = channel.lock();
            if result.is_err() {
                state.phase = Phase::Failed;
            }
            state.endpoint = None;
            state.links = [const { None }; PLAYERS];
            (state.members, state.direct) = (0, 0);
        });
    match worker {
        Ok(_) => Box::into_raw(Box::new(Room {
            shared,
            outbox,
            stop,
            done,
        })),
        Err(_) => std::ptr::null_mut(),
    }
}

/// # Safety
/// The game calls these functions serially on its main thread. The pointer
/// must be a live handle from open. The buffers must belong to the caller.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_room_poll(room: &Room, status: &mut RoomStatus) {
    let mut state = room.shared.lock();
    let set = !matches!(state.phase, Phase::Starting | Phase::Joining);
    *status = RoomStatus {
        clock: if set { state.clock.read() } else { 0.0 },
        ping_ms: state.ping,
        phase: state.phase as u8,
        me: state.me,
        members: state.members,
        direct: state.direct,
        code: state.code,
    };
}

/// # Safety
/// As in poll. The data must be readable for its size.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_room_send(
    room: &Room,
    to: u8,
    data: *const u8,
    size: u32,
    reliable: bool,
) -> bool {
    let size = size as usize;
    let limit = if reliable { MAX_LETTER } else { MAX_DATAGRAM };
    {
        let state = room.shared.lock();
        let ready = matches!(state.phase, Phase::Open | Phase::Joined);
        let known = to == EVERYONE || (state.has(to as usize) && to != state.me);
        if !ready || !known || size == 0 || size > limit {
            return false;
        }
    }
    let data = unsafe { std::slice::from_raw_parts(data, size) };
    let frame = [&[to], data].concat().into();
    room.outbox.try_send(Letter { reliable, frame }).is_ok()
}

/// # Safety
/// As in poll. The output must be writable for its capacity.
/// A message that does not fit is dropped, so offer room for the largest.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_room_receive(
    room: &Room,
    from: &mut u8,
    output: *mut u8,
    capacity: u32,
) -> u32 {
    let mut state = room.shared.lock();
    if state.phase == Phase::Joining {
        return 0; // The clock that gives messages their meaning is not set yet.
    }
    while let Some(Letter { reliable, frame }) = state.inbox.pop_front() {
        if reliable {
            state.waiting[frame[0] as usize] -= frame.len() + 64;
        }
        let data = &frame[1..];
        if data.len() <= capacity as usize {
            *from = frame[0];
            unsafe { output.copy_from_nonoverlapping(data.as_ptr(), data.len()) };
            return data.len() as u32;
        }
    }
    0
}

/// # Safety
/// Call exactly once for each non-null handle, after the final poll.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_room_close(room: *mut Room) {
    let room = unsafe { Box::from_raw(room) };
    let _ = room.stop.send(());
    // The thread finishes by itself in the rare case that it needs longer.
    let _ = room.done.recv_timeout(Duration::from_millis(450));
}
