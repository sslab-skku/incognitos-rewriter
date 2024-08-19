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

CMD="$E9TOOL -Os -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL  -M  -P 'plugin($PLUGIN).patch()'"

add_patch_opt "--loader-base=0xe9e9000"
# Avoid overflowing to direct-maped area
# add_patch_opt "--mem-lb=-0x70000000"
# NOTE: While higher values  might work, We set this to a conservative value to avoid overwriting addresses that may be reserved
add_patch_opt "--mem-lb=-0x30000000"
add_patch_opt "--mem-ub=-0x08000000"
# add_patch_opt "--debug"
#
#
# add_patch_opt '-Oscratch-stack=true'
add_patch_opt '--batch=true'
add_patch_opt '--mem-mapping-size=32768'

# add_plugin_opt "--debug"
# add_plugin_opt "--abi=naked"
# add_plugin_opt "--Obblen=5"
# add_plugin_opt "--Oblock=always"
# add_plugin_opt "--call-addr=0x101cdbc0"
add_plugin_opt "--call-addr=$ADDR"
add_plugin_opt "$PLUGIN_FLAGS"

CMD="$CMD $TARGET -o $OUTPUT"

echo "$CMD"
rm -rf log
eval "$CMD" 2>&1 | tee log
