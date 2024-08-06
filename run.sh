#!/bin/bash

PLUGIN="\"install/e9IncognitOSPlugin.so\""
E9TOOL="install/e9tool"
TARGET=$1

add_plugin_opt() {
	OPT=$1
	CMD="$CMD --plugin=$PLUGIN:'$OPT'"
}

add_patch_opt() {
	OPT=$1
	CMD="$CMD --option='$OPT'"
}

CMD="./$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL  -M  -P 'plugin($PLUGIN).patch()'"

add_patch_opt "--loader-base=0xe9e9000"
# Avoid overflowing to direct-maped area
# add_patch_opt "--mem-lb=-0x70000000"
# NOTE: While higher values  might work, We set this to a conservative value to avoid overwriting addresses that may be reserved
add_patch_opt "--mem-lb=-0x30000000"
add_patch_opt "--mem-ub=-0x08000000"
# add_patch_opt "--debug"

# add_plugin_opt "--debug"
add_plugin_opt "--abi=naked"
add_plugin_opt "--Obblen=5"
add_plugin_opt "--Oblock=always"
add_plugin_opt "--call-addr=0x101cdbc0"

CMD="$CMD $TARGET"

echo "$CMD"
rm -rf log
eval "$CMD" 2>&1 | tee log
