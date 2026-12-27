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
if [[ "$mode" != Dmg && ( ! -x "$editor" || ! -x "$batch/Mac/Build.sh" ) ]]; then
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
    local start
    start=$(mktemp)
    # The editor recompiles streaming metadata for each material. A cold shader
    # cache can otherwise starve the parallel garbage collector on this path.
    "$editor" "$project" -run=AuthorCity -AllowCommandletRendering -RenderOffscreen \
        -unattended -nosplash -NoP4 -NoSound -NoLiveCoding -stdout "$shader_options" \
        "-ini:Engine:[/Script/Engine.GarbageCollectionSettings]:gc.AllowParallelGC=False"
    test -s "Content/Generated/M_NS_LowBeam.uasset"
    test -s "Content/Generated/M_NS_Frost.uasset"
    test -s "Content/Generated/M_NS_RoadMotion.uasset"
    test -s "Content/Generated/M_NS_Ghost.uasset"
    test -s "Content/Generated/M_NS_Sea.uasset"
    test -s "Content/Generated/T_NS_Clouds.uasset"
    test -s "Content/Generated/T_NS_RoadWear.uasset"
    test -s "Content/Generated/T_NS_Torn.uasset"
    test -s "Content/Generated/T_NS_SkyMirror.uasset"
    test -s "Content/Generated/T_NS_StreetMirror.uasset"
    test -s "Content/Generated/MPC_NS_Around.uasset"
    for i in Bounce Lean Shut; do
        test -s "Content/Generated/T_NS_$i.uasset"
    done
    for i in {0..18}; do
        test -s "Content/Generated/M_NS_$i.uasset"
    done
    for i in 0 7 9 10 11; do
        test -s "Content/Generated/M_NS_Thin_$i.uasset"
    done
    # Everything in this folder is packed, so what the bake no longer makes has to go.
    find Content/Generated -type f ! -newer "$start" -delete
    rm "$start"
}

verify_app() {
    local app=$1 binary
    codesign --verify --deep --strict "$app"
    binary=$(plutil -extract CFBundleExecutable raw -o - "$app/Contents/Info.plist")
    if [[ -z "$binary" || "$binary" == */* || ! -x "$app/Contents/MacOS/$binary" ]]; then
        echo "Missing game executable in $app." >&2
        return 1
    fi
    lipo -verify_arch arm64 "$app/Contents/MacOS/$binary"
}

package_game() (
    build_target Nightspan "$1"
    # UAT merges into an existing archive and leaves removed plugins behind.
    # Archive into a fresh directory, then swap in the verified bundle.
    local output="$PWD/Artifacts/$1/Mac" archive
    mkdir -p "$output"
    archive=$(mktemp -d "$PWD/Artifacts/.archive.XXXXXX")
    trap 'rm -rf -- "$archive"' EXIT
    "$batch/RunUAT.sh" BuildCookRun -project="$project" -nop4 -installed -unattended \
        -nocompileeditor -skipbuildeditor -platform=Mac -clientconfig="$1" -target=Nightspan \
        -cook -stage -pak -iostore -compressed -package -archive -nodebuginfo \
        -archivedirectory="$archive" -utf8output -UbtArgs="-MaxParallelActions=2" \
        -AdditionalCookerOptions="$shader_options"
    # Unreal qualifies Shipping bundles and their executable with the target.
    # Normalize the outer Finder name only, preserving the signed contents.
    local built="$archive/Mac/Nightspan.app"
    if [[ -d "$archive/Mac/Nightspan-Mac-$1.app" ]]; then
        built="$archive/Mac/Nightspan-Mac-$1.app"
    fi
    if [[ "$1" == Shipping ]]; then
        # Debug and local symbols name this Mac's folders. Leave them out of the download.
        strip -Sx "$built/Contents/MacOS/"* 2>/dev/null
        codesign --force --sign - --preserve-metadata=identifier,entitlements,flags "$built"
    fi
    verify_app "$built"
    if [[ -d "$output/Nightspan.app" ]]; then
        mv "$output/Nightspan.app" "$archive/previous.app"
    fi
    if ! mv "$built" "$output/Nightspan.app"; then
        if [[ -d "$archive/previous.app" ]]; then
            mv "$archive/previous.app" "$output/Nightspan.app"
        fi
        exit 1
    fi
    echo "Packaged $output/Nightspan.app"
)

disk_image() (
    local app="$PWD/Artifacts/Shipping/Mac/Nightspan.app"
    local output="$PWD/Artifacts/Nightspan-Mac.dmg" temporary
    if [[ ! -d "$app" ]]; then
        echo "Build Shipping before creating the disk image." >&2
        exit 1
    fi
    verify_app "$app"
    temporary=$(mktemp -d "$PWD/Artifacts/.image.XXXXXX")
    trap 'rm -rf -- "$temporary"' EXIT
    mkdir "$temporary/volume"
    ditto "$app" "$temporary/volume/Nightspan.app"
    ln -s /Applications "$temporary/volume/Applications"
    hdiutil create -quiet -format UDZO -fs HFS+ -volname Nightspan \
        -srcfolder "$temporary/volume" "$temporary/Nightspan.dmg"
    hdiutil verify -quiet "$temporary/Nightspan.dmg"
    mv -f "$temporary/Nightspan.dmg" "$output"
    echo "Created $output"
    echo "Local build only. This step does not sign or notarize the disk image."
)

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
    Dmg) disk_image ;;
    *)
        echo "Usage: Tools/Build/mac.sh [Icon|Editor|Materials|Play|Development|Shipping|Dmg]" >&2
        exit 2
        ;;
esac
