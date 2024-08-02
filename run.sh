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

CMD="./$E9TOOL -Os -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL  -M  -P 'plugin($PLUGIN).patch()'"

add_patch_opt "--loader-base=0xe9e9000"
# Avoid overflowing to direct-maped area
add_patch_opt "--mem-lb=-0x70000000"
add_patch_opt "--debug"

add_plugin_opt "--debug"
add_plugin_opt "--abi=naked"
add_plugin_opt "--Obblen=5"
add_plugin_opt "--Oblock=always"

CMD="$CMD $TARGET"

echo "$CMD"
rm -rf log
eval "$CMD" 2>&1 | tee log
