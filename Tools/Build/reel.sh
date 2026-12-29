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
declare -a headers
settings=('r.DynamicRes.OperationMode 0' 'r.ScreenPercentage 100'
          'r.SecondaryScreenPercentage.GameViewport 100' 'r.AntiAliasingMethod 0')
ffmpeg=(ffmpeg -nostdin -n -v error -xerror -filter_complex_threads 2 -threads 1)

# All clips in a cut must share the same H.264 headers and decode delay for stream copy.
verify_video() {
    local video=$1 width=$2 count=$3 info field signature
    info=$(ffprobe -v error -threads 2 -err_detect explode -count_frames -show_streams \
        -show_data_hash sha256 -of default=nw=1 "$video")
    for field in codec_name=h264 profile=High level=42 "width=$width" height=1080 pix_fmt=yuv420p color_range=tv \
        color_space=bt709 color_transfer=bt709 color_primaries=bt709 avg_frame_rate=60/1 \
        time_base=1/15360 "nb_frames=$count" "nb_read_frames=$count"; do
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
}

encode() {
    local mode=$1 name=$2 images=$3 start=$4 count=$5
    local base="$work/clips/$name" params=lookahead-threads=1
    local wide='scale=1920:1080' mobile='scale=960:1080'
    local color=':flags=lanczos:in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p,setsar=1'
    color+=',setparams=range=tv:colorspace=bt709:color_primaries=bt709:color_trc=bt709'
    local codec=(-an -frames:v "$count" -c:v libx264 -preset veryfast -profile:v high -level:v 4.2 -threads:v 3
                 -pix_fmt yuv420p -color_range tv -colorspace bt709 -color_primaries bt709 -color_trc bt709
                 -video_track_timescale 15360 -movflags +faststart)
    # Reserve more of the reel's byte budget for the opening two passes.
    if [[ $name != speedway && $name != fastbend ]]; then params+=:vbv-init=0.32; fi
    local input=(-framerate 60 -start_number "$start" -start_number_range 1 -i "$images/%06d.bmp")
    local desktop=(-map '[wide]' "${codec[@]}" -refs:v 4 -crf 18 -maxrate 13M -bufsize 14M
                   -x264-params "$params" "$base.mp4")
    local phone=(-map '[mobile]' "${codec[@]}" -refs:v 5 -crf 19 -maxrate 6.4M -bufsize 7M
                 -x264-params lookahead-threads=1 "$base-mobile.mp4")
    local suffixes graph
    case "$mode" in
        both)
            mobile="crop=1440:1620:720:0,$mobile"
            graph="[0:v]split=2[w][m];[w]$wide$color[wide];[m]$mobile$color[mobile]"
            "${ffmpeg[@]}" "${input[@]}" -filter_complex "$graph" "${desktop[@]}" "${phone[@]}"
            suffixes=("" -mobile) ;;
        wide)
            "${ffmpeg[@]}" "${input[@]}" -filter_complex "[0:v]$wide$color[wide]" "${desktop[@]}"
            suffixes=("") ;;
        portrait)
            "${ffmpeg[@]}" "${input[@]}" -filter_complex "[0:v]$mobile$color[mobile]" "${phone[@]}"
            suffixes=(-mobile) ;;
    esac

    local suffix width scale first duration
    duration=$(awk -v n="$count" 'BEGIN {printf "%.9f", n/60}')
    for suffix in "${suffixes[@]}"; do
        width=1920
        scale=$wide
        if [[ $suffix == -mobile ]]; then width=960; scale=$mobile; fi
        verify_video "$base$suffix.mp4" "$width" "$count"
        if (( frames == 0 )); then
            # Use the uncompressed opening frame and JPEG's full-range BT.601 coefficients.
            printf -v first '%06d.bmp' "$start"
            "${ffmpeg[@]}" -i "$images/$first" -filter_complex \
                "[0:v]$scale:flags=lanczos:in_range=full:out_range=full:out_color_matrix=bt601,format=yuvj444p,setsar=1[poster]" \
                -map '[poster]' -frames:v 1 -threads:v 1 -q:v 2 -update 1 "$work/poster$suffix.jpg"
        fi
        printf "file 'clips/%s%s.mp4'\nduration %s\n" "$name" "$suffix" "$duration" >>"$work/drive$suffix.ffconcat"
    done
}

record() {
    local mode=$1 name=$2 scenario=$3 lead=$4 start=$5 count=$6
    shift 6
    local width=2880 label=$name
    if [[ $mode == portrait ]]; then width=1440; label+=-mobile; fi
    local log="$work/$label.log" capture="$take-$label" end=$((start + count))
    local images first list='' i setting commands=''
    echo "Recording $label ($count frames)"
    for ((i=start; i<end; ++i)); do list+="$i,"; done
    for setting in "${settings[@]}"; do commands+="$setting,"; done
    commands=${commands%,}
    case "$name" in
        speedway|ledger) commands+=',showhud,r.PostProcessing.DisableMaterials 1' ;;
    esac
    if ! "$game" -windowed "-ResX=$width" -ResY=1620 -unattended -NoPause -NoSplash -NoScreenMessages \
        -RenderOffscreen -NoSaveConfig -NoWrite -nosound -stdout -FullStdOutLogOutput "-abslog=$work/$label-ue.log" \
        -DefaultViewportMouseCaptureMode=NoCapture '-ini:Input:[/Script/Engine.InputSettings]:bCaptureMouseOnLaunch=False' \
        -UseFixedTimeStep -NightHigh -NightHUD=0 -NightWarmup=48 -NightFPS=60 -NightBitmap "-NightTake=$capture" \
        -NightFixed=1 -NightWeatherFixed=1 "-NightDrive=$scenario" "-NightLeadIn=$lead" "-NightLength=$end" \
        "-NightFrames=${list%,}" "-ExecCmds=$commands" "$@" >"$log" 2>&1 ||
       ! grep -Fq "NightDrive completed=$end/$end " "$log" ||
       ! grep -Fq "emergencyResets=0" "$log" ||
       sed '/LogExit: Preparing to exit/q' "$log" | grep -E 'Fatal error|: Error:|Ensure condition failed'; then
        echo "Playback failed, see $log" >&2
        exit 1
    fi
    for setting in "${settings[@]}"; do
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
    if [[ $(ffprobe -v error -show_entries stream=width,height -of csv=p=0 "$images/$first") != "$width,1620" ]]; then
        echo "Unexpected viewport size in $images" >&2
        exit 1
    fi
    encode "$mode" "$name" "$images" "$start" "$count"
    # Keep only one shot's bitmaps on disk. Leave them in place if either encode fails.
    rm -- "$images"/[0-9][0-9][0-9][0-9][0-9][0-9].bmp
    rmdir "$images"
}

shot() {
    # Give the riders, rivals and aircraft room to move in the phone frame.
    case "$1" in
        speedway|fastbend|jumbo|ledger)
            record wide "$@"
            record portrait "$@" ;;
        *) record both "$@" ;;
    esac
    frames=$((frames + $5))
}

# Name, drive, automatic lead-in, first recorded frame and count, all at 60 Hz.
shot speedway race 708 0 222 -NightRace=20 -NightSkill=4 -NightTraffic=0 -NightVehicle=7 -NightCamera=chase \
    -NightPace=350 -NightTime=16:34 -NightWeather=Clear
shot fastbend road 275 0 204 -NightRoad=406 -NightStation=623 -NightForward=1 -NightLane=0 -NightVehicle=38 \
    -NightPace=167 -NightTime=17:37 -NightWeather=Clear -NightTraffic=0 -NightCamera=chase
shot helix garage 0 52 240 -NightGarage=7 -NightPlane=0,1 -NightTraffic=1 -NightTime=17:46 -NightWeather=Clear \
    -NightKeys=1.SpaceBar.290,68.V.222,82.Gamepad_LeftX.156.-100
shot neon road 812 20 210 -NightVehicle=23 -NightRoad=102 -NightStation=102 -NightForward=0 -NightLane=0 \
    -NightPace=151 -NightTime=05:30 -NightWeather=AfterRain -NightFinish=1 -NightTraffic=2 -NightCamera=cockpit
shot harbor garage 0 186 282 -NightGarage=8 -NightBoat=6,-200,505,0 -NightTraffic=1 -NightTime=18:13 \
    -NightWeather=Clear -NightKeys=1.W.466,64.SpaceBar.233
shot daybreak road 319 40 204 -NightRoad=259 -NightStation=2772 -NightForward=1 -NightLane=0 -NightVehicle=37 \
    -NightPace=108 -NightCamera=cockpit -NightTraffic=0 -NightWeather=Clear -NightTime=06:14
shot bank default 0 195 300 -NightVehicle=7 -NightTime=17:42 -NightWeather=Clear -NightTraffic=0 \
    -NightPointer=6.521.562 -NightKeys=2.M,10.LeftMouseButton.2,18.SpaceBar,24.W.470,40.SpaceBar.142
shot jumbo garage 0 309 252 -NightGarage=7 -NightPlane=23,0 -NightTraffic=1 -NightTime=16:57 -NightWeather=Clear \
    -NightKeys=1.BackSpace.65,80.SpaceBar.479,280.W.80
shot tunnel road 210 0 210 -NightVehicle=6 -NightCamera=nose -NightRoad=262 -NightStation=1916 -NightForward=1 \
    -NightLane=0 -NightPace=350 -NightTime=12:55 -NightWeather=Clear -NightFinish=3 -NightTraffic=0
shot capstan launch 0 222 216 -NightLaunch=4 -NightVehicle=3 -NightTraffic=0 -NightCamera=chase -NightWeather=Clear \
    -NightTime=17:35 -NightKeys=8.W.429
shot ski garage 0 115 215 -NightGarage=8 -NightBoat=0,-661,1880,-90 -NightTraffic=0 -NightTime=13:35 \
    -NightWeather=Clear -NightKeys=1.W.326,64.SpaceBar.135,162.D.15,196.A.33,270.D.31
shot ledger race 616 60 204 -NightRace=42 -NightSkill=4 -NightTraffic=0 -NightVehicle=33 -NightCamera=chase \
    -NightPace=350 -NightTime=16:45 -NightWeather=Clear
shot channel garage 0 144 204 -NightGarage=8 -NightBoat=7,-512.5,1464,-90 -NightTraffic=0 -NightTime=17:28 \
    -NightWeather=Clear -NightKeys=1.W.345,5.C,54.SpaceBar.288
shot backflip launch 0 209 204 -NightLaunch=11 -NightVehicle=39 -NightTraffic=0 -NightCamera=chase \
    -NightWeather=Clear -NightTime=17:25 -NightKeys=8.W.403,220.Gamepad_LeftY.136.-100
shot express road 370 0 198 -NightRoad=370 -NightStation=1190 -NightForward=1 -NightLane=0 -NightVehicle=24 \
    -NightPace=284 -NightTraffic=1 -NightCamera=chase -NightTime=18:23 -NightWeather=Clear -NightFinish=0

# Rebuild a continuous 60 Hz clock from packet order. Keep the presentation
# offset of each B-frame even if the concat demuxer rounds a clip's duration.
for suffix in "" -mobile; do
    width=1920
    if [[ $suffix == -mobile ]]; then width=960; fi
    IFS=, read -r first_dts tick <<<"${headers[$width]##* }"
    dts="(N*$tick-$((-first_dts)))"
    clock="setts=pts='$dts+round((PTS-DTS)/$tick)*$tick':dts='$dts':duration=$tick"
    video="$work/drive$suffix.mp4"
    "${ffmpeg[@]}" -f concat -auto_convert 0 -i "$work/drive$suffix.ffconcat" -map 0:v:0 -an -c:v copy \
        -bsf:v "$clock" -video_track_timescale 15360 -movie_timescale 15360 -movflags +faststart "$video"
    verify_video "$video" "$width" "$frames"
    if (( $(wc -c <"$video") > 98000000 )); then
        echo "$video exceeds the landing page size limit" >&2
        exit 1
    fi
done
rm -- "$work"/clips/*.mp4 "$work"/drive{,-mobile}.ffconcat
rmdir "$work/clips"
echo "Staged $frames frames of gameplay in $work. Site is unchanged."
