#!/bin/bash
# Render the landing page loop from a packaged Development build.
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

encode() {
    local suffix=$1 filter=$2 length=$3
    local clip="$work/$scene$suffix.mp4"
    shift 3
    ffmpeg -nostdin -v error -xerror -framerate "$fps" -start_number 0 -i "$images/%06d.png" \
        -frames:v "$length" -an -vf "${filter}scale=out_color_matrix=bt709:out_range=tv,format=yuv420p" \
        -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:v libx264 -threads 4 \
        -preset slow -profile:v high "$@" "$clip"
    [[ $(frame_count "$clip") == "$length" ]]
    echo "file '$scene$suffix.mp4'" >>"$work/shots$suffix.txt"
}

record() {
    local mode=$1 scene=$2 car=$3 lead=$4 count=$5
    shift 5
    local suffix= width=1920 fps=60
    if [[ $mode == mobile ]]; then
        # The existing narrow viewport lens gives the rear corners room even at 9:21.
        suffix=-mobile
        width=960
        fps=30
        lead=$((lead / 2))
        count=$((count / 2))
    fi
    local log="$work/$scene$suffix.log" images
    echo "$car at $scene$suffix"
    "$game" -windowed "-ResX=$width" -ResY=1080 -unattended -NoPause -NoSplash -NoScreenMessages \
        -RenderOffscreen -NoWrite -nosound -stdout -FullStdOutLogOutput "-abslog=$work/$scene$suffix-ue.log" \
        -NightHigh -NightHUD=0 -NightWarmup=180 "-NightFPS=$fps" -NightMovie "-NightTake=$take$suffix" \
        "-NightDrive=$scene" "-NightVehicle=$car" "-NightLeadIn=$lead" "-NightLength=$count" \
        "$@" >"$log" 2>&1
    if ! grep -Fq "NightDrive completed=$count/$count " "$log" ||
       ! grep -q "emergencyResets=0" "$log" || grep -Eq 'Fatal error|: Error:|Ensure condition failed' "$log"; then
        echo "Playback failed, see $log" >&2
        exit 1
    fi
    images=$(sed -n "s/^.*NightDrive $scene car=.* dir=//p" "$log" | tr -d '\r')
    if [[ "$images" != /*/Saved/Captures/"$scene"/"$take$suffix" || ! -s "$images/000000.png" ]]; then
        echo "Missing or unexpected capture directory in $log" >&2
        exit 1
    fi
    if [[ $(ffprobe -v error -select_streams v:0 -show_entries stream=width,height \
        -of csv=p=0 "$images/000000.png") != "$width,1080" ]]; then
        echo "Unexpected viewport size in $images" >&2
        exit 1
    fi
    if [[ $mode != mobile ]]; then
        encode "" "" "$count" -crf 19 -maxrate 8M -bufsize 14M -level:v 4.2
        frames=$((frames + count))
    fi
    if [[ $mode != desktop ]]; then
        # Bikes and cockpit already fit. Use their raw frames, avoiding another encode generation.
        encode -mobile 'fps=30,crop=960:1080,' "$((count * 30 / fps))" -crf 21 -maxrate 3M -bufsize 6M -level:v 4.0
    fi
    if [[ "$scene" == hero ]]; then
        ffmpeg -nostdin -v error -i "$images/000000.png" -frames:v 1 -q:v 2 "$work/poster$suffix.jpg"
    fi
    # Only discard this take's raw frames after verifying its encoded clip.
    rm -- "$images"/[0-9][0-9][0-9][0-9][0-9][0-9].png
    rmdir "$images"
}

chase() {
    record desktop "$@"
    record mobile "$@"
}

chase hero Vesper 510 240
record both lantern Wraith 478 210
record both tunnel Halcyon 198 180 -NightCamera=cockpit
chase road Alba 1590 210 -NightRoad=299 -NightStation=300
record both highbank Kite 584 180
chase crown Kestrel 305 210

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
