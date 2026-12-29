#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 hacha
# clang with its checks for undefined behaviour, as the simulator's compiler (./test.sh --ub). They end the program: an
# index past an array's end, an int that overflows, a float past what an int holds. Shifts of negative numbers are left
# out: the base has them, and every compiler it is built with does the same there.
exec cc -fsanitize=undefined,float-cast-overflow,local-bounds -fno-sanitize=shift-base -fno-sanitize-recover=all -g "$@"
