#!/bin/sh
# SPDX-License-Identifier: MIT
# The computer's C compiler with the sanitizers on, as the one program name that fm1-base's tools/build.py takes in CC
# (fm1/build.sh host: the simulator for test/random_player.py). Not shift-base: fm1-base's fastmath.h shifts a negative
# number left, which every compiler it is built with does as it expects.
exec cc -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize=shift-base -fno-sanitize-recover=undefined \
    -fno-omit-frame-pointer "$@"
