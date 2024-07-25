#!/bin/bash
#
# Copyright (C) 2022 National University of Singapore
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.
# set -eux

if [ -t 1 ]; then
	RED="\033[31m"
	GREEN="\033[32m"
	YELLOW="\033[33m"
	BOLD="\033[1m"
	OFF="\033[0m"
else
	RED=
	GREEN=
	YELLOW=
	BOLD=
	OFF=
fi

set -e

VERSION=2af20197b8060de8eb682db595d7714a0ef34df7
PLUGIN="e9IncognitOSPlugin"

# STEP (1): install e9patch if necessary:
if [ ! -x e9patch-$VERSION/e9patch ]; then
	if [ ! -f e9patch-$VERSION.zip ]; then
		echo -e "${GREEN}$0${OFF}: downloading e9patch-$VERSION.zip..."
		wget -O e9patch-$VERSION.zip https://github.com/GJDuck/e9patch/archive/$VERSION.zip
	fi

	echo -e "${GREEN}$0${OFF}: extracting e9patch-$VERSION.zip..."
	unzip e9patch-$VERSION.zip

	echo -e "${GREEN}$0${OFF}: building e9patch..."
	cd e9patch-$VERSION
	./build.sh
	cd ..
	echo -e "${GREEN}$0${OFF}: e9patch has been built..."
else
	echo -e "${GREEN}$0${OFF}: using existing e9patch..."
fi

# STEP (2): build the E9Tool plugin:
echo -e "${GREEN}$0${OFF}: building the e9afl plugin..."

CMD="g++ -std=c++11 -fPIC -shared -o $PLUGIN.so -O2 $PLUGIN.cpp CFG.cpp -I e9patch-$VERSION/src/e9tool/"
echo "$CMD"
eval "$CMD"

strip $PLUGIN.so
chmod a-x $PLUGIN.so

# STEP (5): build the installation package:
rm -rf install
mkdir -p install
cp e9patch-$VERSION/e9patch install
cp e9patch-$VERSION/e9tool install
cp e9patch-$VERSION/e9compile.sh install
mv $PLUGIN.so install


E9COMPILE="install/e9compile.sh"

CMD="$E9COMPILE trampoline.c"
echo "$CMD"
eval "$CMD"

echo -e "${GREEN}$0${OFF}: done!"
