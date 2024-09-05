#!/bin/bash

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" &>/dev/null && pwd)

PLUGIN="\"$SCRIPT_DIR/install/e9IncognitOSPlugin.so\""
E9TOOL="$SCRIPT_DIR/install/e9tool"

TARGET=$1
OUTPUT=$2
ADDR=$3

[[ "${TARGET}" != "" ]] || echo "Target or output not specified"
[[ "${OUTPUT}" != "" ]] || echo "Target or output not specified"
[[ "${ADDR}" != "" ]] || echo "Trampline address not specified"

add_plugin_opt() {
	OPT=$1
	CMD="$CMD --plugin=$PLUGIN:'$OPT'"
}

add_patch_opt() {
	OPT=$1
	CMD="$CMD --option='$OPT'"
}

add_tool_opt() {
	OPT=$1
	CMD="$CMD $OPT"
}

CMD="$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"

# CMD="./$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL  -M  -P 'plugin($PLUGIN).patch()'"

# E9tool option
# Less compression results in significantly less virtual mappings but bloat the
# binary size
add_tool_opt "--compression=0"
add_tool_opt "--Dsync=4096"
# add_tool_opt "--debug"

# E9patch options
# The default value is too high
# add_patch_opt "--loader-base=0xe9e9000"
# add_patch_opt "--loader-base=0x0fff000"
add_patch_opt "--loader-base=0x1000000"

# Restricting the address ranges for the trampoline to avoid confliting with
# other address spaces like direct-mapped. While higher values might work, we set this to a conservative
# value
add_patch_opt "--mem-lb=0x00000000"
add_patch_opt "--mem-ub=0x01000000"
# add_patch_opt "--debug"

# add_patch_opt "--loader-static=true"

# Turn on all optimization options (see e9patch --help)
# add-patch-opt '-c=0'
add_patch_opt '-OCFR=true'
add_patch_opt '-Oscratch-stack=true'
add_patch_opt '-Oorder=true'
# add_patch_opt '--batch=true'
add_patch_opt '--mem-granularity=4096'
# add_patch_opt '--OCFR-hacks=true'

# TODO: have a better way to pass these options from other scripts
# Our plugin options
# add_plugin_opt "--debug"
# add_plugin_opt "--abi=naked"
# add_plugin_opt "--Obblen=5"
# add_plugin_opt "--Oblock=always"
add_plugin_opt "--call-addr=$ADDR"
add_plugin_opt "$PLUGIN_FLAGS"



CMD="$CMD $TARGET $EXTRA_FLAGS -o $OUTPUT"

echo "$CMD"
rm -rf log
eval "$CMD" 2>&1 | tee log
