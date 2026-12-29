#!/bin/bash
# Stage a new loop for review. Game builds and releases leave the live page alone.
set -euo pipefail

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
echo "Recording $take"
frames=0
frame_count() {
    ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$1"
}

# Give each cut the same frame clock. Concatenating MP4 clips rounds some
# durations to milliseconds and introduces short or long frames at cuts.
append_frames() {
    local images=$1 count=$2 suffix=$3 width=$4 filter=$5 start=$6
    local raw="$work/drive$suffix.yuv"
    ffmpeg -nostdin -v error -xerror -threads 1 -filter_threads 1 -framerate 60 -start_number "$start" -i "$images/%06d.bmp" \
        -frames:v "$count" -an -vf "${filter}scale=iw/2:ih/2:flags=lanczos:out_color_matrix=bt709:out_range=tv,format=yuv420p" \
        -c:v rawvideo -threads 1 -f rawvideo - >>"$raw"
    [[ $(wc -c <"$raw") -eq $(((frames + count) * width * 1080 * 3 / 2)) ]]
}

record() {
    local format=$1 shot=$2 vehicle=$3 camera=$4 lead=$5 count=$6
    shift 6
    local suffix='' width=3840 output=1920 filter=''
    if [[ $format == narrow ]]; then
        suffix=-mobile
        width=1920
        output=960
        # Let the portrait camera leave road under the wheels for the page
        # title. Follow the rider's lean through the left bend at Lantern.
        case "$shot" in
            lanternlink) width=2240; filter='crop=1920:2160:24:0,' ;;
            sounding|helm) width=2240; filter='crop=1920:2160,' ;;
        esac
    fi
    local name="$shot$suffix"
    local log="$work/$name.log" capture="$take-$name" images
    local scenario=road start=0 total=$count first
    local playback=(-NightMovie "-NightVehicle=$vehicle" "-NightLeadIn=$lead")
    if [[ $vehicle == plane || $vehicle == boat ]]; then
        # The road driver handles its own lead-in. Fly and steer manually
        # from frame zero, recording only the part after the approach.
        local list='' i
        scenario=garage
        start=$lead
        total=$((lead + count))
        for ((i=start; i<total; ++i)); do list+="$i,"; done
        playback=("-NightFrames=${list%,}")
    else
        # High normally renders at 50-53% of 4K and reconstructs from earlier
        # frames. Render roads at native size and let the 2x downsample smooth edges.
        local settings=('r.DynamicRes.OperationMode 0' 'r.ScreenPercentage 100'
                        'r.SecondaryScreenPercentage.GameViewport 100' 'r.AntiAliasingMethod 0')
        local setting cvar value commands='' queries=''
        for setting in "${settings[@]}"; do
            commands+="$setting,"
            queries+="${setting% *},"
        done
        playback+=("-ExecCmds=$commands${queries%,}")
    fi
    printf -v first '%06d.bmp' "$start"
    echo "$vehicle at $name"
    "$game" -windowed "-ResX=$width" -ResY=2160 -unattended -NoPause -NoSplash -NoScreenMessages \
        -RenderOffscreen -NoSaveConfig -NoWrite -nosound -stdout -FullStdOutLogOutput "-abslog=$work/$name-ue.log" \
        -DefaultViewportMouseCaptureMode=NoCapture '-ini:Input:[/Script/Engine.InputSettings]:bCaptureMouseOnLaunch=False' \
        -UseFixedTimeStep -NightHigh -NightHUD=0 -NightWarmup=48 -NightFPS=60 -NightBitmap "-NightTake=$capture" \
        -NightFixed=1 -NightWeatherFixed=1 \
        "-NightDrive=$scenario" "-NightCamera=$camera" "-NightLength=$total" "${playback[@]}" "$@" >"$log" 2>&1
    if ! grep -Fq "NightDrive completed=$total/$total " "$log" ||
       ! grep -q "emergencyResets=0" "$log" ||
       sed "/LogExit: Preparing to exit/q" "$log" | grep -E 'Fatal error|: Error:|Ensure condition failed'; then
        echo "Playback failed, see $log" >&2
        exit 1
    fi
    if [[ $scenario == road ]]; then
        # Only the console queries report the effective values after the High preset.
        for setting in "${settings[@]}"; do
            cvar=${setting% *}
            value=${setting##* }
            if ! grep -Eq "${cvar//./[.]} = \"$value\"[[:space:]]+LastSetBy: Console[[:space:]]*$" "$log"; then
                echo "Could not verify $cvar = $value in $log" >&2
                exit 1
            fi
        done
    fi
    images=$(sed -n "s/^.*NightDrive $scenario car=.* dir=//p" "$log" | tr -d '\r')
    if [[ "$images" != /*/Saved/Captures/"$scenario"/"$capture" || ! -s "$images/$first" ]]; then
        echo "Missing or unexpected capture directory in $log" >&2
        exit 1
    fi
    if [[ $(ffprobe -v error -select_streams v:0 -show_entries stream=width,height \
        -of csv=p=0 "$images/$first") != "$width,2160" ]]; then
        echo "Unexpected viewport size in $images" >&2
        exit 1
    fi
    append_frames "$images" "$count" "$suffix" "$output" "$filter" "$start"
    # Only discard this take's bitmaps after verifying all its frames.
    rm -- "$images"/[0-9][0-9][0-9][0-9][0-9][0-9].bmp
    rmdir "$images"
}

shot() {
    record wide "$@"
    record narrow "$@"
    frames=$((frames + $5))
}

# Shot, garage slot or craft type, camera, then lead-in and duration in 60 Hz frames.
# Each recorded frame is a real step of the game.
shot hero 3 chase 352 102 -NightRoad=370 -NightStation=1244 -NightForward=1 -NightLane=0 -NightPace=166 \
    -NightTime=18:25 -NightWeather=Clear -NightFinish=2
shot beacon plane chase 52 114 -NightGarage=7 -NightPlane=0,1 -NightTraffic=1 -NightTime=17:46 -NightWeather=Clear \
    -NightKeys=1.SpaceBar.164
shot lantern 23 chase 360 96 -NightRoad=102 -NightStation=92 -NightForward=0 -NightLane=0 -NightPace=122 \
    -NightTime=05:33 -NightWeather=AfterRain -NightFinish=1
shot lanternlink 38 chase 520 106 -NightRoad=406 -NightStation=605 -NightForward=1 -NightLane=0 -NightPace=130 \
    -NightTime=18:29 -NightWeather=Clear
shot glasswater boat chase 54 114 -NightGarage=8 -NightBoat=5,-385,86,16 -NightTraffic=1 -NightTime=17:14 -NightWeather=Clear \
    -NightKeys=1.W.166,55.SpaceBar.112,117.A.29,34.Gamepad_RightX.26.57,60.Gamepad_RightX.107.25
shot sounding 6 chase 742 90 -NightRoad=371 -NightStation=460 -NightForward=1 -NightLane=0 -NightPace=220 \
    -NightTime=14:08 -NightWeather=Clear -NightFinish=2
shot helm 30 cockpit 250 102 -NightRoad=297 -NightStation=245 -NightForward=0 -NightLane=0 -NightPace=96 \
    -NightTime=10:15 -NightWeather=Clear
shot crown plane chase 88 120 -NightGarage=7 -NightPlane=12,2 -NightTraffic=1 -NightTime=06:17 -NightWeather=Clear \
    -NightKeys=88.Gamepad_LeftX.12.-10,100.Gamepad_LeftX.12.-13,112.Gamepad_LeftX.30.-16,142.Gamepad_LeftX.15.-14,157.Gamepad_LeftX.15.-12,172.Gamepad_LeftX.12.-10,184.Gamepad_LeftX.23.-9
shot monsoon 9 chase 588 100 -NightRoad=229 -NightStation=622 -NightForward=0 -NightLane=0 -NightPace=190 \
    -NightTime=23:40 -NightWeather=AfterRain
shot kiln 7 chase 532 108 -NightRoad=345 -NightStation=490 -NightForward=1 -NightLane=0 -NightPace=276 \
    -NightTime=17:39 -NightWeather=Clear -NightTraffic=1
shot vault boat chase 198 120 -NightGarage=8 -NightBoat=6,-200,505,0 -NightTraffic=1 -NightTime=18:36 -NightWeather=Clear \
    -NightKeys=1.W.316,64.SpaceBar.162,204.Gamepad_RightX.113.-27
shot portal 24 chase 290 108 -NightRoad=262 -NightStation=1916 -NightForward=1 -NightLane=0 -NightPace=350 \
    -NightTime=12:55 -NightWeather=Clear -NightFinish=3

# Use the opening frame before H.264 compression. Convert limited-range
# BT.709 through RGB to JPEG's full-range BT.601 coefficients.
poster() {
    local raw=$1 width=$2 output=$3
    ffmpeg -nostdin -n -v error -xerror -threads 1 -filter_threads 1 -f rawvideo -pixel_format yuv420p \
        -video_size "${width}x1080" -framerate 60 -i "$raw" -frames:v 1 -an \
        -vf "scale=in_color_matrix=bt709:in_range=tv,format=rgb24,scale=out_color_matrix=bt601:out_range=full,format=yuvj420p" \
        -c:v mjpeg -threads 1 -q:v 2 -huffman optimal -update 1 "$output"
}

for suffix in "" -mobile; do
    width=1920
    quality=(-crf 19 -maxrate 20M -bufsize 22M)
    if [[ $suffix == -mobile ]]; then
        width=960
        quality=(-crf 20 -maxrate 10M -bufsize 11M)
    fi
    # Give fast pans more bits and protect smooth shadows in night shots.
    quality+=(-x264-params "me=umh:subme=9:fast-pskip=0:qcomp=0.72:aq-mode=3:aq-strength=0.85:deblock=-1,-1")
    video="$work/drive$suffix.mp4"
    ffmpeg -nostdin -v error -xerror -threads 1 -filter_threads 1 -f rawvideo -pixel_format yuv420p \
        -video_size "${width}x1080" -framerate 60 -i "$work/drive$suffix.yuv" -an \
        -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:v libx264 -threads 1 \
        -preset slow -profile:v high -level:v 4.2 "${quality[@]}" -movflags +faststart+write_colr "$video"
    [[ $(frame_count "$video") == "$frames" ]]
    poster "$work/drive$suffix.yuv" "$width" "$work/poster$suffix.jpg"
    rm -- "$work/drive$suffix.yuv"
done
echo "Staged $frames frames of gameplay in $work. Site is unchanged."
