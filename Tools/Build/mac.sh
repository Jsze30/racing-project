#!/bin/bash
set -euo pipefail

cd "$(dirname "$0")/../.."
project="$PWD/Nightspan.uproject"
app_name="The Racing Project"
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
    local identity="Content/SourceArt/Identity" runtime="Content/AppIcons"
    local source="$identity/TheRacingProject.png" default_icon="$runtime/53.png"
    local assets="Build/Mac/Resources/Assets.xcassets"
    local icons="$assets/AppIcon.appiconset"
    local generator="Tools/Build/prepare_icon.swift" favicon="Site/icon.png"
    local newest="Tools/Build/mac.sh" input output
    local -a alternatives previews
    previews=("$default_icon")
    for input in "$identity"/{1,21,29,32,46,54}.png; do
        alternatives+=("$input")
        previews+=("$runtime/${input##*/}")
    done
    for input in "$generator" "$source" "${alternatives[@]}"; do
        if [[ ! -s "$input" ]]; then
            echo "Missing icon input: $input" >&2
            exit 1
        fi
        if [[ "$input" -nt "$newest" ]]; then newest="$input"; fi
    done
    for output in "${previews[@]}" "$favicon" "$assets/Contents.json" "$icons/Contents.json" \
        "$icons"/Nightspan-{16,32,128,256,512}@{1,2}x.png; do
        if [[ ! -s "$output" || "$newest" -nt "$output" ]]; then
            swift "$generator" "$source" "$assets" "$favicon" "$default_icon" "${alternatives[@]}"
            return
        fi
    done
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
    local app=$1 binary key
    codesign --verify --deep --strict "$app"
    for key in CFBundleName CFBundleDisplayName; do
        if [[ "$(plutil -extract "$key" raw -o - "$app/Contents/Info.plist")" != "$app_name" ]]; then
            echo "Expected $key to be '$app_name' in $app." >&2
            return 1
        fi
    done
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
    local built="$archive/Mac/Nightspan.app"
    if [[ -d "$archive/Mac/Nightspan-Mac-$1.app" ]]; then
        built="$archive/Mac/Nightspan-Mac-$1.app"
    fi
    # Xcode can replace CFBundleName with the target name even when the
    # display name is correct. Only repair known names in the fresh archive.
    local plist="$built/Contents/Info.plist" bundle_name
    bundle_name=$(plutil -extract CFBundleName raw -expect string -o - "$plist")
    if [[ "$1" == Shipping || "$bundle_name" != "$app_name" ]]; then
        local before="$archive/ent-before.plist" after="$archive/ent-after.plist"
        codesign -d --entitlements - --xml "$built" > "$before"
        if [[ "$bundle_name" != "$app_name" ]]; then
            case "$1:$bundle_name" in
                Development:Nightspan|Shipping:Nightspan|Shipping:Nightspan-Mac-Shipping)
                    plutil -replace CFBundleName -string "$app_name" "$plist" ;;
                *)
                    echo "Unexpected $1 CFBundleName '$bundle_name' in $built." >&2
                    return 1 ;;
            esac
        fi
        local entitlements="Build/Mac/Resources/Nightspan.entitlements"
        if [[ "$1" == Shipping ]]; then
            # Debug and local symbols name this Mac's folders. Leave them out of the download.
            strip -Sx "$built/Contents/MacOS/"* 2>/dev/null
            codesign --force --sign - --preserve-metadata=identifier,flags --entitlements "$entitlements" "$built"
        else
            codesign --force --sign - --preserve-metadata=identifier,entitlements,flags "$built"
        fi
        codesign -d --entitlements - --xml "$built" > "$after"
        python3 - "$1" "$before" "$after" "$entitlements" <<'PY'
import plistlib
import sys
from pathlib import Path

mode, original, result, configured = sys.argv[1:]
expected = plistlib.loads(Path(original).read_bytes())
if mode == "Shipping":
    # Xcode can inject debugger access for local signing. No other changes are allowed.
    debug = "com.apple.security.get-task-allow"
    expected.pop(debug, None)
    shipping = plistlib.loads(Path(configured).read_bytes())
    if plistlib.dumps(expected) != plistlib.dumps(shipping):
        sys.exit("Unexpected Shipping entitlements in the Xcode archive or configuration")
signed = plistlib.loads(Path(result).read_bytes())
if plistlib.dumps(signed) != plistlib.dumps(expected):
    sys.exit(f"Unexpected entitlements after signing {mode}")
PY
    fi
    verify_app "$built"
    local destination="$output/$app_name.app"
    if [[ -d "$destination" ]]; then
        mv "$destination" "$archive/previous.app"
    fi
    if ! mv "$built" "$destination"; then
        if [[ -d "$archive/previous.app" ]]; then
            mv "$archive/previous.app" "$destination"
        fi
        exit 1
    fi
    echo "Packaged $destination"
)

disk_image() (
    local app="$PWD/Artifacts/Shipping/Mac/$app_name.app"
    local output="$PWD/Artifacts/${app_name// /-}-Mac.dmg" temporary
    local legacy="$PWD/Artifacts/Nightspan-Mac.dmg"
    if [[ ! -d "$app" ]]; then
        echo "Build Shipping before creating the disk image." >&2
        exit 1
    fi
    verify_app "$app"
    temporary=$(mktemp -d "$PWD/Artifacts/.image.XXXXXX")
    trap 'rm -rf -- "$temporary"' EXIT
    mkdir "$temporary/volume"
    ditto "$app" "$temporary/volume/$app_name.app"
    ln -s /Applications "$temporary/volume/Applications"
    hdiutil create -quiet -format UDZO -fs HFS+ -volname "$app_name" \
        -srcfolder "$temporary/volume" "$temporary/game.dmg"
    hdiutil verify -quiet "$temporary/game.dmg"
    # Older updaters download the same image by its original release name.
    ln "$temporary/game.dmg" "$temporary/legacy.dmg"
    mv -f "$temporary/game.dmg" "$output"
    mv -f "$temporary/legacy.dmg" "$legacy"
    echo "Created $output and $legacy"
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
