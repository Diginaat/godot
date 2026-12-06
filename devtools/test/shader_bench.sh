#!/usr/bin/env bash
# Shader and pipeline compilation benchmark (Linux port of shader_bench.ps1).
#
# Adds COUNT distinct StandardMaterial3D shaders in one frame
# (misc/large_world_test_project/shader_bench.tscn) and prints the stall of
# that frame, the time until frames are smooth again and the compile counters.
#
# usage: devtools/test/shader_bench.sh [--build NAME] [--label L] [--count N]
#        [--repeats N] [--cold] [--mv] [--out DIR] [--set SETTING=VALUE]...
#        [-- extra scene args]
#
# --set overrides a project setting for the runs, through a temporary
# override.cfg in the project (removed on exit), for example
# --set rendering/shader_compiler/low_priority_ubershaders=true.
# The NVIDIA driver's disk cache is off for every run (__GL_SHADER_DISK_CACHE=0):
# it is kept per executable, and its state differed between two builds by 10x
# in pipeline creation time on warm runs, which hid the code's effect. Warm
# runs measure Godot's own shader and pipeline caches only.
# --cold clears Godot's shader and pipeline caches before every run, so nothing
# is loaded from any cache. Without --cold, one untimed run fills the caches
# first (warm runs).

set -u
repo="$(cd "$(dirname "$0")/../.." && pwd)"
build=""
label="run"
count=120
repeats=3
cold=0
mv=0
out="$repo/devtools/out/shader_bench"
extra=()
settings=()
while [ $# -gt 0 ]; do
	case "$1" in
	--build) build="$2"; shift 2 ;;
	--label) label="$2"; shift 2 ;;
	--count) count="$2"; shift 2 ;;
	--repeats) repeats="$2"; shift 2 ;;
	--cold) cold=1; shift ;;
	--mv) mv=1; shift ;;
	--out) out="$2"; shift 2 ;;
	--set) settings+=("$2"); shift 2 ;;
	--) shift; extra=("$@"); break ;;
	*) echo "unknown argument $1"; exit 2 ;;
	esac
done

exe="$repo/bin/godot${build:+_$build}.linuxbsd.editor.x86_64.mono"
[ -x "$exe" ] || exe="$repo/bin/godot${build:+_$build}.linuxbsd.editor.x86_64"
[ -x "$exe" ] || { echo "missing editor binary for build '$build'"; exit 2; }
project="$repo/misc/large_world_test_project"
user_dir="${XDG_DATA_HOME:-$HOME/.local/share}/godot/app_userdata/Native Large World Rendering Tests"
mkdir -p "$out"

if [ ${#settings[@]} -gt 0 ]; then
	override="$project/override.cfg"
	[ -e "$override" ] && { echo "$override exists already; not overwriting it"; exit 2; }
	trap 'rm -f "$override"' EXIT
	for setting in "${settings[@]}"; do
		path="${setting%%=*}"
		# The first path component is the section, the rest the key.
		printf '[%s]\n%s=%s\n' "${path%%/*}" "${path#*/}" "${setting#*=}" >> "$override"
	done
fi

scene_args=("--count=$count")
[ "$mv" = 1 ] && scene_args+=("--mv")
scene_args+=("${extra[@]}")
base=(--verbose --path "$project" --rendering-driver vulkan --quit-after 20000 res://shader_bench.tscn -- "${scene_args[@]}")
kind="$([ "$cold" = 1 ] && echo cold || echo warm)$([ "$mv" = 1 ] && echo _mv)"

export __GL_SHADER_DISK_CACHE=0
if [ "$cold" = 0 ]; then
	"$exe" "${base[@]}" > /dev/null 2>&1
fi

failed=0
for r in $(seq 1 "$repeats"); do
	log="$out/shader_bench_${label}_${kind}_$r.log"
	if [ "$cold" = 1 ]; then
		rm -rf "$user_dir/shader_cache" "$user_dir/vulkan" "$project/.godot/shader_cache"
		"$exe" --clear-shader-cache "${base[@]}" > "$log" 2>&1
	else
		"$exe" "${base[@]}" > "$log" 2>&1
	fi
	code=$?
	echo "[$label $kind #$r exit $code] $(grep '^SHADER_BENCH:' "$log")"
	grep -E '^SHADER_STATS: (TOTAL|SceneForwardClusteredShaderRD) |^PIPELINE_STATS:|^FORWARD_PIPELINE_STATS' "$log" | sed 's/^/    /'
	if [ "$cold" = 1 ] && ! grep -qE '^SHADER_STATS: TOTAL .* cached=0 ' "$log"; then
		echo "    WARNING: cold run loaded shader variants from a cache"
		failed=1
	fi
	if [ "$code" != 0 ] || ! grep -q '^SHADER_BENCH:' "$log" || grep -q 'SCRIPT ERROR:' "$log"; then
		failed=1
	fi
done
exit $failed
