#!/bin/bash
# Stage a new loop for review. Game builds and releases leave the live page alone.
set -euo pipefail

cd "$(dirname "$0")/../.."
game="${NIGHTSPAN_APP:-$PWD/Artifacts/Development/Mac/Nightspan.app}/Contents/MacOS/Nightspan"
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
shot hero 3 chase 352 102 -NightRoad=370 -NightStation=1068 -NightForward=1 -NightLane=0 -NightPace=300 \
    -NightTime=18:42 -NightWeather=Clear
shot beacon plane chase 52 114 -NightGarage=7 -NightPlane=0,1 -NightTraffic=1 -NightTime=17:46 -NightWeather=Clear \
    -NightKeys=1.SpaceBar.163,42.V.122,78.A.27,132.W.23
shot lantern 23 chase 640 96 -NightRoad=222 -NightStation=22 -NightForward=0 -NightLane=0 -NightPace=350 \
    -NightTime=06:10 -NightWeather=AfterRain -NightFinish=1
shot lanternlink 38 chase 482 106 -NightRoad=406 -NightStation=605 -NightForward=1 -NightLane=0 -NightPace=135 \
    -NightTime=19:15 -NightWeather=Clear
shot glasswater boat chase 54 114 -NightGarage=8 -NightBoat=5,-385,86,16 -NightTraffic=1 -NightTime=17:14 -NightWeather=Clear \
    -NightKeys=1.W.166,55.SpaceBar.112,117.A.29,34.Gamepad_RightX.26.57,60.Gamepad_RightX.107.25
shot sounding 6 chase 614 90 -NightRoad=371 -NightStation=460 -NightForward=1 -NightLane=0 -NightPace=280 \
    -NightTime=16:48 -NightWeather=Cloudy -NightFinish=2
shot helm 30 cockpit 250 102 -NightRoad=297 -NightStation=255 -NightForward=0 -NightLane=0 -NightPace=110 \
    -NightTime=15:45 -NightWeather=Drizzle
shot crown plane chase 88 120 -NightGarage=7 -NightPlane=12,2 -NightTraffic=1 -NightTime=06:17 -NightWeather=Clear \
    -NightKeys=1.SpaceBar.206,52.D.30,79.W.22,135.A.46,174.W.23
shot monsoon 9 chase 588 100 -NightRoad=229 -NightStation=772 -NightForward=0 -NightLane=0 -NightPace=287 \
    -NightTime=23:40 -NightWeather=Rain
shot kiln 7 chase 532 108 -NightRoad=345 -NightStation=490 -NightForward=1 -NightLane=0 -NightPace=276 \
    -NightTime=18:08 -NightWeather=Clear -NightTraffic=1
shot vault boat chase 198 120 -NightGarage=8 -NightBoat=6,-200,505,0 -NightTraffic=1 -NightTime=18:36 -NightWeather=Clear \
    -NightKeys=1.W.316,64.SpaceBar.162,204.Gamepad_RightX.113.-27
shot portal 24 chase 308 108 -NightRoad=262 -NightStation=1916 -NightForward=1 -NightLane=0 -NightPace=350 \
    -NightTime=12:55 -NightWeather=Cloudy

for suffix in "" -mobile; do
    width=1920
    quality=(-crf 19 -maxrate 13M -bufsize 15M)
    if [[ $suffix == -mobile ]]; then
        width=960
        quality=(-crf 20 -maxrate 6M -bufsize 8M)
    fi
    video="$work/drive$suffix.mp4"
    ffmpeg -nostdin -v error -xerror -threads 1 -filter_threads 1 -f rawvideo -pixel_format yuv420p \
        -video_size "${width}x1080" -framerate 60 -i "$work/drive$suffix.yuv" -an \
        -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:v libx264 -threads 1 \
        -preset slow -profile:v high -level:v 4.2 "${quality[@]}" -movflags +faststart+write_colr "$video"
    [[ $(frame_count "$video") == "$frames" ]]
    ffmpeg -nostdin -v error -threads 1 -filter_threads 1 -i "$video" -frames:v 1 -q:v 2 "$work/poster$suffix.jpg"
    rm -- "$work/drive$suffix.yuv"
done
echo "Staged $frames frames of gameplay in $work. Site is unchanged."
