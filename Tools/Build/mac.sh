#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/../.."
project="$PWD/Nightspan.uproject"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
batch="$engine/Build/BatchFiles"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
cores=$(sysctl -n hw.logicalcpu)
unused=$(( cores > 4 ? cores - 4 : 1 ))
shader_options="-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=$unused,[DevOptions.Shaders]:NumUnusedShaderCompilingThreadsDuringGame=$unused,[DevOptions.Shaders]:ShaderCompilerCoreCountThreshold=128"
mode=${1:-Development}
if [[ ! -x "$editor" || ! -x "$batch/Mac/Build.sh" ]]; then
    echo "Install Unreal Engine 5.9 or set UE_ROOT to the directory containing Engine." >&2
    exit 1
fi

prepare_icon() {
    local source="Content/SourceArt/Identity/Nightspan.png"
    local assets="Build/Mac/Resources/Assets.xcassets" size scale raster filename separator=""
    local icons="$assets/AppIcon.appiconset"
    if [[ -s "$icons/Contents.json" && "$icons/Contents.json" -nt "$source" &&
          "$icons/Contents.json" -nt "$0" ]]; then
        return
    fi
    mkdir -p "$icons"
    printf '%s\n' '{"info":{"author":"xcode","version":1}}' > "$assets/Contents.json"
    {
        printf '{"images":['
        for size in 16 32 128 256 512; do
            for scale in 1 2; do
                raster=$((size * scale))
                filename="Nightspan-${size}@${scale}x.png"
                sips -z "$raster" "$raster" "$source" --out "$icons/$filename" >/dev/null
                printf '%s{"idiom":"mac","size":"%sx%s","scale":"%sx","filename":"%s"}' \
                    "$separator" "$size" "$size" "$scale" "$filename"
                separator=","
            done
        done
        printf '],"info":{"author":"xcode","version":1}}\n'
    } > "$icons/Contents.json.tmp"
    mv "$icons/Contents.json.tmp" "$icons/Contents.json"
}

build_target() {
    prepare_icon
    "$batch/Mac/Build.sh" "$1" Mac "$2" -Project="$project" -WaitMutex \
        -MaxParallelActions=2 -NoUBA -NoUBALocal -NoHotReloadFromIDE
}

author_materials() {
    "$editor" "$project" -run=AuthorCity -AllowCommandletRendering -RenderOffscreen \
        -unattended -nosplash -NoP4 -NoSound -NoLiveCoding -stdout "$shader_options"
    for i in {0..16}; do
        test -s "Content/Generated/M_NS_$i.uasset"
    done
}

package_game() {
    build_target Nightspan "$1"
    "$batch/RunUAT.sh" BuildCookRun -project="$project" -nop4 -installed -unattended \
        -nocompileeditor -skipbuildeditor -platform=Mac -clientconfig="$1" -target=Nightspan \
        -cook -stage -pak -iostore -compressed -package -archive -nodebuginfo \
        -archivedirectory="$PWD/Artifacts/$1" -utf8output -UbtArgs="-MaxParallelActions=2" \
        -AdditionalCookerOptions="$shader_options"
}

case "$mode" in
    Icon) prepare_icon ;;
    Editor) build_target NightspanEditor Development ;;
    Materials) author_materials ;;
    Play)
        shift
        "$editor" "$project" -game -NoSplash -NoP4 "$shader_options" \
            "-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False" "$@"
        ;;
    Development|Shipping)
        build_target NightspanEditor Development
        author_materials
        package_game "$mode"
        ;;
    *)
        echo "Usage: Tools/Build/mac.sh [Icon|Editor|Materials|Play|Development|Shipping]" >&2
        exit 2
        ;;
esac
