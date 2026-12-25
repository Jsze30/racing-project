#!/bin/bash
# Render the landing page loop from a packaged Development build, at twice its size so that edges come out clean.
set -euo pipefail

cd "$(dirname "$0")/../.."
game="$PWD/Artifacts/Development/Mac/Nightspan.app/Contents/MacOS/Nightspan"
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

record() {
    local fps=$1 shot=$2 car=$3 camera=$4 lead=$5 count=$6
    shift 6
    local suffix='' width=3840 filter=''
    local quality=(-crf 19 -maxrate 10M -bufsize 15M -level:v 4.2)
    if [[ $fps == 30 ]]; then
        suffix=-mobile
        quality=(-crf 20 -maxrate 4M -bufsize 6M -level:v 4.0)
        # Keep the tighter bike and cockpit framing. Give chase cars the narrow viewport lens.
        if [[ $camera == cockpit || $car == 5 || $car == 6 ]]; then
            filter='crop=1920:2160,'
        else
            width=1920
        fi
        # Both schedules use the same elapsed time. Key events stay on their own 120 Hz clock.
        lead=$((lead / 2))
        count=$((count / 2))
    fi
    local name="$shot$suffix"
    local log="$work/$name.log" clip="$work/$name.mp4" capture="$take-$name" images
    echo "$car at $name"
    "$game" -windowed "-ResX=$width" -ResY=2160 -unattended -NoPause -NoSplash -NoScreenMessages \
        -RenderOffscreen -NoSaveConfig -NoWrite -nosound -stdout -FullStdOutLogOutput "-abslog=$work/$name-ue.log" \
        -DefaultViewportMouseCaptureMode=NoCapture '-ini:Input:[/Script/Engine.InputSettings]:bCaptureMouseOnLaunch=False' \
        -UseFixedTimeStep -NightHigh -NightHUD=0 -NightWarmup=48 "-NightFPS=$fps" -NightMovie "-NightTake=$capture" \
        -NightFixed=1 -NightWeatherFixed=1 \
        -NightDrive=road "-NightVehicle=$car" "-NightCamera=$camera" "-NightLeadIn=$lead" "-NightLength=$count" \
        "$@" >"$log" 2>&1
    if ! grep -Fq "NightDrive completed=$count/$count " "$log" ||
       ! grep -q "emergencyResets=0" "$log" ||
       sed "/LogExit: Preparing to exit/q" "$log" | grep -E 'Fatal error|: Error:|Ensure condition failed'; then
        echo "Playback failed, see $log" >&2
        exit 1
    fi
    images=$(sed -n 's/^.*NightDrive road car=.* dir=//p' "$log" | tr -d '\r')
    if [[ "$images" != /*/Saved/Captures/road/"$capture" || ! -s "$images/000000.png" ]]; then
        echo "Missing or unexpected capture directory in $log" >&2
        exit 1
    fi
    if [[ $(ffprobe -v error -select_streams v:0 -show_entries stream=width,height \
        -of csv=p=0 "$images/000000.png") != "$width,2160" ]]; then
        echo "Unexpected viewport size in $images" >&2
        exit 1
    fi
    ffmpeg -nostdin -v error -xerror -framerate "$fps" -start_number 0 -i "$images/%06d.png" \
        -frames:v "$count" -an -vf "${filter}scale=iw/2:ih/2:flags=lanczos:out_color_matrix=bt709:out_range=tv,format=yuv420p" \
        -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:v libx264 -threads 4 \
        -preset slow -profile:v high "${quality[@]}" "$clip"
    [[ $(frame_count "$clip") == "$count" ]]
    echo "file '$name.mp4'" >>"$work/shots$suffix.txt"
    if [[ $shot == hero ]]; then
        ffmpeg -nostdin -v error -i "$images/000000.png" -vf scale=iw/2:ih/2:flags=lanczos -frames:v 1 -q:v 2 "$work/poster$suffix.jpg"
    fi
    # Only discard this take's raw frames after verifying its encoded clip.
    rm -- "$images"/[0-9][0-9][0-9][0-9][0-9][0-9].png
    rmdir "$images"
}

shot() {
    record 60 "$@"
    record 30 "$@"
    frames=$((frames + $5))
}

# Shot, garage slot, camera, then lead-in and duration in 60 Hz frames.
# The replay uses game time at both frame rates. No speed-up or frame interpolation.
shot hero 3 chase 352 102 -NightRoad=370 -NightStation=1068 -NightForward=1 -NightLane=0 -NightPace=300 \
    -NightTime=18:42 -NightWeather=Clear
shot lantern 2 chase 640 96 -NightRoad=222 -NightStation=22 -NightForward=0 -NightLane=0 -NightPace=350 \
    -NightTime=06:10 -NightWeather=AfterRain -NightFinish=1
shot lanternlink 5 chase 482 106 -NightRoad=406 -NightStation=605 -NightForward=1 -NightLane=0 -NightPace=135 \
    -NightTime=19:15 -NightWeather=Clear
shot sounding 6 chase 614 90 -NightRoad=371 -NightStation=460 -NightForward=1 -NightLane=0 -NightPace=280 \
    -NightTime=16:48 -NightWeather=Cloudy -NightFinish=2
shot helm 8 cockpit 250 102 -NightRoad=297 -NightStation=255 -NightForward=0 -NightLane=0 -NightPace=110 \
    -NightTime=15:45 -NightWeather=Drizzle
shot monsoon 9 chase 588 100 -NightRoad=229 -NightStation=772 -NightForward=0 -NightLane=0 -NightPace=287 \
    -NightTime=23:40 -NightWeather=Rain
shot kiln 7 chase 532 108 -NightRoad=345 -NightStation=490 -NightForward=1 -NightLane=0 -NightPace=276 \
    -NightTime=18:08 -NightWeather=Clear -NightTraffic=1
shot portal 4 chase 308 108 -NightRoad=262 -NightStation=1916 -NightForward=1 -NightLane=0 -NightPace=350 \
    -NightTime=12:55 -NightWeather=Cloudy

for suffix in "" -mobile; do
    # Keep the AVC stream and the MP4 color tags consistent across cuts.
    ffmpeg -nostdin -v error -f concat -i "$work/shots$suffix.txt" -an -c copy \
        -bsf:v h264_metadata=colour_primaries=1:transfer_characteristics=1:matrix_coefficients=1 \
        -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
        -movflags +faststart+write_colr "$work/drive$suffix.mp4"
done
[[ $(frame_count "$work/drive.mp4") == "$frames" ]]
[[ $(frame_count "$work/drive-mobile.mp4") == "$((frames / 2))" ]]
cp "$work"/{poster.jpg,poster-mobile.jpg,drive.mp4,drive-mobile.mp4} Site/
echo "Saved $frames frames of gameplay to Site. Individual shots and logs are in $work."
