#!/bin/bash
# Stage a new loop for review. Game builds and releases leave the live page alone.
set -euo pipefail
export LC_ALL=C

cd "$(dirname "$0")/../.."
game="${NIGHTSPAN_APP:-$PWD/Artifacts/Development/Mac/The Racing Project.app}/Contents/MacOS/Nightspan"
if [[ ! -x "$game" ]]; then
    echo "Build the Development app before capturing gameplay." >&2
    exit 1
fi
command -v ffmpeg >/dev/null && command -v ffprobe >/dev/null || {
    echo "Capturing the reel needs ffprobe and ffmpeg with libx264." >&2
    exit 1
}

mkdir -p Saved/Gameplay
work=$(mktemp -d "$PWD/Saved/Gameplay/take-XXXXXXXX")
take=${work##*/}
mkdir "$work/clips"
echo "Recording in $work"
frames=0
wrap=43 # Move the first 43 frames of Rosso to the end, so frame 59 plays into 60.
declare -a headers cuts
ffmpeg=(ffmpeg -nostdin -n -v error -xerror -filter_threads 2 -threads 1)

# All clips in a cut must share the same H.264 headers and decode delay for stream copy.
verify_video() {
    local video=$1 width=$2 height=$3 count=$4 starts=${5:-0} info field signature
    info=$(ffprobe -v error -show_streams -show_data_hash sha256 -of default=nw=1 "$video")
    for field in codec_name=h264 profile=High level=51 "width=$width" "height=$height" pix_fmt=yuv420p color_range=tv \
        color_space=bt709 color_transfer=bt709 color_primaries=bt709 avg_frame_rate=60/1 \
        time_base=1/15360 "nb_frames=$count"; do
        if ! grep -Fxq "$field" <<<"$info"; then
            echo "Expected $field in $video" >&2
            exit 1
        fi
    done
    signature=$(grep '^extradata_hash=SHA256:' <<<"$info")
    signature+=" $(ffprobe -v error -read_intervals '%+#1' -show_entries packet=dts,duration -of csv=p=0 "$video")"
    if [[ "$signature" != "${headers[$width]:-$signature}" ]]; then
        echo "Incompatible H.264 headers or timestamps in $video" >&2
        exit 1
    fi
    headers[$width]=$signature
    # Decoded presentation order must advance by exactly 256 ticks at 60 Hz.
    if ! ffprobe -v error -threads 2 -err_detect explode -show_entries frame=key_frame,pts,duration:frame_side_data= \
        -of csv=p=0 "$video" | awk -F, -v count="$count" -v starts="$starts" '
        BEGIN { n = split(starts, cut, " "); frame = 0 }
        NF {
            if ($2 != frame * 256 || $3 != 256) bad = 1
            if ($1 == 1 && frame != cut[++key]) bad = 1
            ++frame
        }
        END { exit (bad || key != n || frame != count) }'; then
        echo "Unexpected frame count, clock or keyframes in $video" >&2
        exit 1
    fi
}

encode() {
    local view=$1 name=$2 images=$3 start=$4 count=$5 rate=$6
    local suffix='' width=2560 height=1440 crop='' pass first
    if [[ $view != wide ]]; then suffix=-mobile; width=1536; height=1728; fi
    # Exclude the guardrail posters in Pursuit and frame the Corsair more tightly on desktop.
    case "$view:$name" in
        wide:pursuit) crop='crop=2816:1584:760:384,' ;;
        portrait:pursuit) crop='crop=1872:2106:165:165,' ;;
        wide:runway) crop='crop=2880:1620:480:270,' ;;
        center:*) crop='crop=1920:2160:960:0,' ;;
    esac
    local base="$work/clips/$name$suffix" scale="${crop}scale=$width:$height:flags=lanczos:in_range=full"
    local filter="$scale:out_range=tv:out_color_matrix=bt709,format=yuv420p,setsar=1"
    filter+=',setparams=range=tv:colorspace=bt709:color_primaries=bt709:color_trc=bt709'
    # Each segment has its own analysis pass. Stitchable keeps the PPS stable across bitrates.
    local output
    for pass in 1 2; do
        output=(-f null -)
        if (( pass == 2 )); then
            output=(-video_track_timescale 15360 -movie_timescale 15360 -movflags +faststart "$base.mp4")
        fi
        "${ffmpeg[@]}" -framerate 60 -start_number "$start" -start_number_range 1 -i "$images/%06d.bmp" \
            -frames:v "$count" -an -vf "$filter" -c:v libx264 -preset medium -profile:v high -level:v 5.1 \
            -threads:v 3 -refs:v 4 -b:v "${rate}M" -rc-lookahead 40 -sc_threshold 0 \
            -x264-params lookahead-threads=1:stitchable=1 -pass "$pass" -passlogfile "$base" \
            -pix_fmt yuv420p -color_range tv -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
            "${output[@]}"
    done
    verify_video "$base.mp4" "$width" "$height" "$count"
    if [[ $name == rosso ]]; then
        # Use the uncompressed opening frame and JPEG's full-range BT.601 coefficients.
        printf -v first '%06d.bmp' "$start"
        "${ffmpeg[@]}" -i "$images/$first" -vf "$scale:out_range=full:out_color_matrix=bt601,format=yuvj444p,setsar=1" \
            -frames:v 1 -threads:v 1 -q:v 2 -update 1 "$work/poster$suffix.jpg"
    fi
}

record() {
    local mode=$1 name=$2 scenario=$3 lead=$4 start=$5 count=$6 length=$7
    local rate=$8 phone_rate=$9 width=3840 height=2160 label=$name
    shift 9
    if [[ $mode == portrait ]]; then
        width=2160; height=2430; label+=-mobile; rate=$phone_rate
    fi
    local log="$work/$label.log" capture="$take-$label" end=$((start + count))
    if (( start < 0 || count < 1 || count > 150 || end > length )); then
        echo "Capture range outside playback for $label" >&2
        exit 1
    fi
    local images first list='' i setting commands
    echo "Recording $label ($count frames)"
    for ((i=start; i<end; ++i)); do list+="$i,"; done
    # The road exposure material can blur scenery even with Unreal's motion blur off.
    local settings=('r.DynamicRes.OperationMode 0' 'r.ScreenPercentage 100'
                    'r.SecondaryScreenPercentage.GameViewport 100' 'r.AntiAliasingMethod 0')
    if [[ $scenario == race ]]; then settings+=(showhud); fi
    settings+=('r.PostProcessing.DisableMaterials 1' 'r.MotionBlurQuality 0')
    printf -v commands '%s,' "${settings[@]}"
    if ! "$game" -windowed "-ResX=$width" "-ResY=$height" -unattended -NoPause -NoSplash -NoScreenMessages \
        -RenderOffscreen -NoSaveConfig -NoWrite -nosound -stdout -FullStdOutLogOutput "-abslog=$work/$label-ue.log" \
        -DefaultViewportMouseCaptureMode=NoCapture '-ini:Input:[/Script/Engine.InputSettings]:bCaptureMouseOnLaunch=False' \
        -UseFixedTimeStep -NightHigh -NightHUD=0 -NightWarmup=48 -NightFPS=60 -NightBitmap "-NightTake=$capture" \
        -NightFixed=1 -NightWeatherFixed=1 "-NightDrive=$scenario" "-NightLeadIn=$lead" "-NightLength=$length" \
        "-NightFrames=${list%,}" "-ExecCmds=${commands%,}" "$@" >"$log" 2>&1 ||
       ! grep -Fq "NightDrive completed=$length/$length " "$log" ||
       ! grep -Fq "emergencyResets=0" "$log" ||
       sed '/LogExit: Preparing to exit/q' "$log" | grep -E 'Fatal error|: Error:|Ensure condition failed'; then
        echo "Playback failed, see $log" >&2
        exit 1
    fi
    for setting in "${settings[@]}"; do
        # The race HUD toggle doesn't report a value.
        if [[ $setting == showhud ]]; then continue; fi
        if ! grep -Fq "${setting% *} = \"${setting##* }\"" "$log"; then
            echo "Could not verify $setting in $log" >&2
            exit 1
        fi
    done
    images=$(sed -n "s/^.*NightDrive $scenario car=.* dir=//p" "$log" | tr -d '\r')
    printf -v first '%06d.bmp' "$start"
    if [[ "$images" != /*/Saved/Captures/"$scenario"/"$capture" || ! -s "$images/$first" ]]; then
        echo "Missing or unexpected capture directory in $log" >&2
        exit 1
    fi
    if [[ $(ffprobe -v error -show_entries stream=width,height -of csv=p=0 "$images/$first") != "$width,$height" ]]; then
        echo "Unexpected viewport size in $images" >&2
        exit 1
    fi
    if [[ $mode == both ]]; then
        encode center "$name" "$images" "$start" "$count" "$phone_rate"
        mode=wide
    fi
    if [[ $name == rosso ]]; then
        encode "$mode" rosso-tail "$images" "$start" "$wrap" "$rate"
        start=$((start + wrap))
        count=$((count - wrap))
    fi
    encode "$mode" "$name" "$images" "$start" "$count" "$rate"
    # Keep only one shot's bitmaps on disk. Leave them in place if either encode fails.
    rm -- "$images"/[0-9][0-9][0-9][0-9][0-9][0-9].bmp
    rmdir "$images"
}

append_clip() {
    local suffix
    for suffix in "" -mobile; do
        printf "file 'clips/%s%s.mp4'\n" "$1" "$suffix" >>"$work/drive$suffix.ffconcat"
    done
    cuts+=("$frames")
    frames=$((frames + $2))
}

shot() {
    local count=$5
    if [[ $1 == rosso ]]; then
        if (( wrap < 1 || wrap >= count )); then echo "Invalid Rosso split" >&2; exit 1; fi
        count=$((count - wrap))
    fi
    # Capture a wider field of view where a center crop would cut off the action.
    case "$1" in
        rosso|fastbend|metropolis|speedway|pursuit|summit|glasswater|vector)
            record wide "$@"
            record portrait "$@" ;;
        *) record both "$@" ;;
    esac
    append_clip "$1" "$count"
}

# Name, drive, lead-in, first frame, count, playback length (60 Hz), desktop and phone rates (Mb/s).
shot rosso road 262 17 150 174 23 16 -NightRoad=30 -NightStation=8 -NightForward=1 -NightLane=0 -NightVehicle=26 \
    -NightPace=186 -NightTime=17:08 -NightWeather=Clear -NightTraffic=2 -NightCamera=chase
shot fastbend road 275 24 123 204 19 14 -NightRoad=406 -NightStation=623 -NightForward=1 -NightLane=0 -NightVehicle=38 \
    -NightPace=167 -NightTime=17:37 -NightWeather=Clear -NightTraffic=0 -NightCamera=chase
shot metropolis road 212 37 140 215 26 18 -NightRoad=135 -NightStation=10 -NightForward=1 -NightLane=0 -NightVehicle=9 -NightPace=204 \
    -NightTime=18:45 -NightWeather=AfterRain -NightFinish=0 -NightTraffic=0 -NightCamera=chase
shot speedway race 718 0 150 222 18 13 -NightRace=20 -NightSkill=2 -NightTraffic=0 -NightVehicle=7 \
    -NightCamera=chase -NightPace=286 -NightTime=16:34 -NightWeather=Clear
shot helix garage 0 86 150 292 18 13 -NightGarage=7 -NightPlane=0,1 -NightTraffic=1 \
    -NightTime=17:46 -NightWeather=Clear -NightKeys=1.SpaceBar.290,68.V.222,82.Gamepad_LeftX.156.-100
shot neon road 812 38 136 230 25 17 -NightVehicle=23 -NightRoad=102 -NightStation=102 -NightForward=0 -NightLane=0 -NightPace=151 \
    -NightTime=21:48 -NightWeather=AfterRain -NightFinish=1 -NightTraffic=2 -NightCamera=cockpit
shot surge garage 0 264 126 390 21 16 -NightGarage=8 -NightBoat=7,-512.5,1464,-90 -NightFinish=3 -NightTraffic=0 \
    -NightTime=15:36 -NightWeather=Clear -NightSkip=215 -NightKeys=1.W.387,54.SpaceBar.332,164.D.13,199.A.24,248.D.14,320.A.18
shot pursuit road 285 86 148 247 23 16 -NightRoad=373 -NightStation=1770 -NightForward=0 -NightLane=0 -NightVehicle=41 -NightPace=148 \
    -NightTime=14:36 -NightWeather=Clear -NightFinish=0 -NightTraffic=2 -NightCamera=chase
shot runway garage 0 170 144 360 20 15 -NightGarage=7 -NightPlane=13,0 -NightFinish=2 -NightTraffic=0 -NightTime=18:42 -NightWeather=Clear \
    -NightSkip=90 -NightKeys=1.BackSpace.65,80.SpaceBar.277,136.W.199,73.Gamepad_RightY.6.100,79.Gamepad_RightX.86.68,165.Gamepad_RightX.192.-18
shot bank default 0 243 150 495 18 12 -NightVehicle=7 -NightTime=17:42 -NightWeather=Clear \
    -NightTraffic=0 -NightPointer=6.521.562 -NightKeys=2.M,10.LeftMouseButton.2,18.SpaceBar,24.W.470,40.SpaceBar.142
shot summit road 281 115 134 249 20 15 -NightRoad=371 -NightStation=565 -NightForward=1 -NightLane=0 -NightVehicle=32 -NightPace=262 \
    -NightTime=22:14 -NightWeather=Clear -NightFinish=0 -NightTraffic=2 -NightCamera=nose
shot glasswater garage 0 54 150 218 18 12 -NightCamera=chase -NightGarage=8 -NightBoat=5,-385,86,16 -NightTraffic=1 \
    -NightTime=17:14 -NightWeather=Clear -NightKeys=1.W.216,55.SpaceBar.142,117.A.29,34.Gamepad_RightX.26.57,60.Gamepad_RightX.122.25
shot daybreak road 437 0 126 130 20 14 -NightRoad=259 -NightStation=2772 -NightForward=1 -NightLane=0 -NightVehicle=37 \
    -NightPace=108 -NightCamera=cockpit -NightTraffic=0 -NightWeather=Clear -NightTime=06:14 \
    -NightKeys=0.Gamepad_RightTriggerAxis.60.17,60.Gamepad_RightTriggerAxis.68.16,64.Gamepad_LeftX.8.18,72.Gamepad_LeftX.8.28,80.Gamepad_LeftX.8.37,88.Gamepad_LeftX.8.40,96.Gamepad_LeftX.8.40,104.Gamepad_LeftX.8.37,112.Gamepad_LeftX.8.30,120.Gamepad_LeftX.8.27
shot vector road 288 38 138 182 23 17 -NightRoad=67 -NightStation=159 -NightForward=0 -NightLane=0 -NightVehicle=31 -NightPace=205 \
    -NightTime=22:36 -NightWeather=AfterRain -NightFinish=0 -NightTraffic=2 -NightCamera=chase
shot express road 370 0 140 198 22 15 -NightRoad=370 -NightStation=1190 -NightForward=1 -NightLane=0 -NightVehicle=24 -NightPace=284 \
    -NightTraffic=1 -NightCamera=chase -NightTime=18:23 -NightWeather=Clear -NightFinish=0

append_clip rosso-tail "$wrap"

# Rebuild a continuous 60 Hz clock from packet order. Keep the presentation
# offset of each B-frame even if the concat demuxer rounds a clip's duration.
join_clips() {
    local suffix=$1 width=$2 height=$3 first_dts tick dts clock video
    IFS=, read -r first_dts tick <<<"${headers[$width]##* }"
    dts="(N*$tick-$((-first_dts)))"
    clock="setts=pts='$dts+round((PTS-DTS)/$tick)*$tick':dts='$dts':duration=$tick"
    video="$work/drive$suffix.mp4"
    "${ffmpeg[@]}" -f concat -auto_convert 0 -i "$work/drive$suffix.ffconcat" -map 0:v:0 -an -c:v copy \
        -bsf:v "$clock" -video_track_timescale 15360 -movie_timescale 15360 -movflags +faststart "$video"
    verify_video "$video" "$width" "$height" "$frames" "${cuts[*]}"
    if (( $(wc -c <"$video") > 95000000 )); then
        echo "$video exceeds the landing page size limit" >&2
        exit 1
    fi
}
join_clips "" 2560 1440
join_clips -mobile 1536 1728
rm -f -- "$work"/clips/*.log "$work"/clips/*.log.mbtree
rm -- "$work"/clips/*.mp4 "$work"/drive{,-mobile}.ffconcat
rmdir "$work/clips"
echo "Staged $frames frames of gameplay in $work. Site is unchanged."
