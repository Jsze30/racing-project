//! A single local controller. The game owns the listener only while pairing or paired.
//! The QR fragment never reaches the site hosting the controller. All control packets
//! go directly between the phone and the Mac in a pinned WebTransport session.
mod room;

use std::{
    net::{IpAddr, Ipv4Addr, SocketAddr},
    sync::{Arc, Mutex},
    thread,
    time::{Duration, Instant},
};

use base64::{Engine, engine::general_purpose::URL_SAFE_NO_PAD};
use qrcodegen::{QrCode, QrCodeEcc};
use tokio::{sync::{oneshot, watch}, time::timeout};
use wtransport::{Connection, Endpoint, Identity, ServerConfig, endpoint::endpoint_side::Server};

const ORIGIN: &str = "https://racing-project-gamma.vercel.app";
const MAX_SIDE: usize = 65;
const LAST_COMMAND: u8 = 16;
const PAIR_WINDOW: Duration = Duration::from_secs(120);
const INPUT_TIMEOUT: Duration = Duration::from_secs(4);
const NEGOTIATION_TIMEOUT: Duration = Duration::from_secs(8);
const IDLE_TIMEOUT: Duration = Duration::from_secs(30);

#[repr(u8)]
#[derive(Clone, Copy)]
enum Phase {
    Starting,
    Pairing,
    Paired,
    Disconnected,
    Expired,
    NoNetwork,
    Failed,
}

struct State {
    phase: Phase,
    code: Option<QrCode>,
    received: Option<Instant>,
    input: [u8; 16],
    display: [u8; 6],
}

type Shared = Arc<Mutex<State>>;

pub struct Phone {
    shared: Shared,
    menu: watch::Sender<Vec<u8>>,
    stop: oneshot::Sender<()>,
    task: thread::JoinHandle<()>,
}

// Bind to one physical interface only. Cellular, USB tunnels, virtual bridges,
// VPNs and public addresses must never become the controller endpoint.
fn local_address() -> Option<Ipv4Addr> {
    if_addrs::get_if_addrs()
        .ok()?
        .into_iter()
        .filter(|a| a.is_oper_up() && a.name.starts_with("en"))
        .filter_map(|a| match a.ip() {
            IpAddr::V4(ip) if ip.is_private() || ip.is_link_local() => {
                Some(((ip.is_link_local(), a.index.unwrap_or(u32::MAX)), ip))
            }
            _ => None,
        })
        .min_by_key(|(rank, _)| *rank)
        .map(|(_, ip)| ip)
}

// What there is to touch goes over one reliable stream, each text after its length,
// and only when it has changed. On a slow link the newest one overtakes the others.
async fn describe(link: &Connection, menu: &mut watch::Receiver<Vec<u8>>) -> Option<()> {
    let mut stream = link.open_uni().await.ok()?.await.ok()?;
    menu.mark_changed();
    loop {
        menu.changed().await.ok()?;
        let message = {
            let text = menu.borrow_and_update();
            [&(text.len() as u16).to_le_bytes()[..], &text[..]].concat()
        };
        stream.write_all(&message).await.ok()?;
    }
}

async fn control(link: &Connection, shared: &Shared) {
    let mut last_sequence = None;
    let mut last_reply = None;
    let mut last_display = [0; 6];
    let mut deadline = tokio::time::Instant::now() + INPUT_TIMEOUT;
    while let Ok(Ok(message)) = tokio::time::timeout_at(deadline, link.receive_datagram()).await {
        let Ok(packet): Result<[u8; 16], _> = message[..].try_into() else {
            continue;
        };
        let seq = u16::from_le_bytes([packet[0], packet[1]]);
        // The two high bits carry held handbrake and nitro independently of commands.
        let command = packet[6] & 0x3f;
        if last_sequence.is_some_and(|last| (seq.wrapping_sub(last) as i16) <= 0)
            || command > LAST_COMMAND
            || (command != 0 && packet[7] == 0)
        {
            continue;
        }
        last_sequence = Some(seq);
        let now = Instant::now();
        deadline = tokio::time::Instant::now() + INPUT_TIMEOUT;
        let display = {
            let mut state = shared.lock().unwrap();
            state.received = Some(now);
            state.input = packet;
            state.display
        };
        if last_reply.is_none_or(|t| now.duration_since(t) >= Duration::from_millis(60))
            || display[0] != last_display[0]
            || display[4] != last_display[4]
        {
            // Echo the input sequence. Older datagrams can arrive after a
            // resume acknowledgement, especially on a congested local link.
            let mut reply = [0; 8];
            reply[..6].copy_from_slice(&display);
            reply[6..].copy_from_slice(&packet[..2]);
            if link.send_datagram(reply).is_err() {
                break;
            }
            last_display = display;
            last_reply = Some(now);
        }
    }
}

async fn exchange(link: Connection, shared: &Shared, menu: &mut watch::Receiver<Vec<u8>>) {
    tokio::select! {
        _ = control(&link, shared) => {}
        _ = describe(&link, menu) => {}
    }
}

// Bound negotiation time separately from the lifetime of a valid connection.
// The browser must present both the intended web origin and the secret path.
// The code's own path works once: the first phone adds a secret to it, and from
// then on only that whole path lets the same phone back in.
async fn admit(server: &Endpoint<Server>, host: &str, path: &str, used: bool) -> (Connection, String) {
    loop {
        let incoming = server.accept().await;
        if !matches!(incoming.remote_address().ip(), IpAddr::V4(v) if v.is_private() || v.is_link_local()) {
            incoming.refuse();
            continue;
        }
        let Ok(Ok(request)) = timeout(NEGOTIATION_TIMEOUT, incoming).await else { continue };
        let known = match request.path().strip_prefix(path) {
            Some(own) => if used { own.is_empty() } else { own.len() == 23 && own.starts_with('/') },
            None => false,
        };
        if request.origin() != Some(ORIGIN) || !known || request.authority() != host {
            request.forbidden().await;
            continue;
        }
        let path = request.path().to_owned();
        if let Ok(session) = request.accept().await { return (session, path); }
    }
}

async fn serve(shared: &Shared, menu: &mut watch::Receiver<Vec<u8>>) -> Result<Phase, Box<dyn std::error::Error>> {
    let Some(ip) = local_address() else {
        return Ok(Phase::NoNetwork);
    };
    let mut nonce = [0u8; 16];
    getrandom::fill(&mut nonce).map_err(|_| "random source unavailable")?;
    let token = URL_SAFE_NO_PAD.encode(nonce);
    let address = ip.to_string();
    let identity = Identity::self_signed_builder()
        .subject_alt_names([address.as_str()])
        .not_before(time::OffsetDateTime::now_utc() - time::Duration::minutes(10))
        .validity_days(1)
        .build()?;
    let pin = URL_SAFE_NO_PAD.encode(identity.certificate_chain().as_slice()[0].hash().as_ref());
    let config = ServerConfig::builder()
        .with_bind_address(SocketAddr::from((ip, 0)))
        .with_identity(identity)
        .max_idle_timeout(Some(IDLE_TIMEOUT))?
        .build();
    let server = Endpoint::server(config)?;
    let host = server.local_addr()?.to_string();
    // The last number tells the page what this game understands. The fragment
    // stays on the phone.
    let url = format!("{ORIGIN}/wheel/#{host}/{token}/{pin}/5");
    let code = QrCode::encode_text(&url, QrCodeEcc::Medium).map_err(|_| "QR overflow")?;
    if code.size() as usize > MAX_SIDE {
        return Ok(Phase::Failed);
    }
    {
        let mut state = shared.lock().unwrap();
        state.code = Some(code);
        state.phase = Phase::Pairing;
    }
    let code = format!("/drive/{token}");
    let first = admit(&server, &host, &code, false);
    let Ok((mut link, path)) = timeout(PAIR_WINDOW, first).await else {
        return Ok(Phase::Expired);
    };
    // Wi-Fi drops out, calls come in and phones reload pages. Keep the door
    // open for this phone until the game closes it.
    loop {
        {
            let mut state = shared.lock().unwrap();
            state.code = None;
            state.input = [0; 16];
            state.received = None;
            state.phase = Phase::Paired;
        }
        let next = admit(&server, &host, &path, true);
        tokio::pin!(next);
        link = tokio::select! {
            (again, _) = &mut next => again,
            _ = exchange(link, shared, menu) => {
                shared.lock().unwrap().phase = Phase::Disconnected;
                next.await.0
            }
        };
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn nightspan_phone_open() -> *mut Phone {
    let (stop, stopped) = oneshot::channel();
    let shared = Arc::new(Mutex::new(State {
        phase: Phase::Starting,
        code: None,
        input: [0; 16],
        received: None,
        display: [0; 6],
    }));
    let channel = shared.clone();
    let (menu, mut texts) = watch::channel(Vec::new());
    let worker = thread::Builder::new()
        .name("Nightspan phone".into())
        .spawn(move || {
            // A cancelled receiver is dropped here and never reused after unwinding.
            let result = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                let Ok(runtime) = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                else {
                    return Phase::Failed;
                };
                runtime.block_on(async {
                    tokio::select! {
                        _ = stopped => Phase::Disconnected,
                        result = serve(&channel, &mut texts) => result.unwrap_or(Phase::Failed),
                    }
                })
            }));
            let mut state = channel.lock().unwrap_or_else(|e| e.into_inner());
            state.phase = result.unwrap_or(Phase::Failed);
            state.code = None;
        });
    match worker {
        Ok(task) => Box::into_raw(Box::new(Phone { shared, menu, stop, task })),
        Err(_) => std::ptr::null_mut(),
    }
}

/// # Safety
/// The game calls these functions serially on its main thread. The pointer
/// must be a live handle from open. The buffers must belong to the caller.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_phone_poll(
    phone: &Phone,
    display: &[u8; 6],
    input: &mut [u8; 16],
    age_ms: &mut u32,
) -> u8 {
    let mut state = phone.shared.lock().unwrap_or_else(|e| e.into_inner());
    state.display = *display;
    *input = state.input;
    *age_ms = state.received.map_or(u32::MAX, |t| {
        t.elapsed().as_millis().min(u32::MAX as u128) as u32
    });
    state.phase as u8
}

/// # Safety
/// As in poll. The text is read only during the call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_phone_show(phone: &Phone, text: *const u8, length: usize) {
    let text = unsafe { std::slice::from_raw_parts(text, length.min(u16::MAX as usize)) };
    phone.menu.send_if_modified(|shown| {
        let new = shown != text;
        if new {
            *shown = text.to_vec();
        }
        new
    });
}

/// # Safety
/// As in poll. The output is a tightly packed row-major square without padding.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_phone_qr(
    phone: &Phone,
    pixels: &mut [u8; MAX_SIDE * MAX_SIDE],
) -> u8 {
    let state = phone.shared.lock().unwrap_or_else(|e| e.into_inner());
    let Some(code) = &state.code else { return 0 };
    let side = code.size();
    for y in 0..side {
        for x in 0..side {
            pixels[(y * side + x) as usize] = code.get_module(x, y) as u8;
        }
    }
    side as u8
}

/// # Safety
/// Call exactly once for each non-null handle, after the final poll.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn nightspan_phone_close(phone: *mut Phone) {
    let phone = unsafe { Box::from_raw(phone) };
    let _ = phone.stop.send(());
    let _ = phone.task.join();
}
