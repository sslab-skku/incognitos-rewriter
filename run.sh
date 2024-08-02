#!/bin/bash

PLUGIN="\"install/e9IncognitOSPlugin.so\""
E9TOOL="install/e9tool"
TARGET=$1

addopt() {
	OPT=$1
	CMD="$CMD --plugin=$PLUGIN:'$OPT'"
}

CMD="./$E9TOOL -O3 --debug --option=--tactic-B2=false  --option=--loader-base=0xe9e9000 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL -O3 -M 'plugin($PLUGIN).match()' -P 'plugin($PLUGIN).patch()'"
# CMD="./$E9TOOL  -M  -P 'plugin($PLUGIN).patch()'"

addopt "--debug"
addopt "--abi=naked"
addopt "--Obblen=5"
addopt "--Oblock=always"

CMD="$CMD $TARGET"

echo "$CMD"
rm -rf log
eval "$CMD" 2>&1 | tee log
