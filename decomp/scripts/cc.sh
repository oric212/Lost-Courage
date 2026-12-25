#!/bin/sh
# cc.sh <source> <output.s> <flags...>: compiles C to assembly and adjusts it for the modern assembler (sony_as.py).
# ee-gcc is a 32-bit program that cannot open files on a Windows folder mounted into the container ("Value too large
# for defined data type"), so it works on a copy in the container's own file system.
set -e
src=$1 out=$2
shift 2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp -r include "$work/"
cp --parents "$src" "$work/"
(cd "$work" && /opt/ee-gcc/bin/ee-gcc "$@" -S "$src" -o out.s)
case " $* " in *" -G0 "*) g0=-G0 ;; *) g0= ;; esac
python3 scripts/sony_as.py "$work/out.s" $g0
cp "$work/out.s" "$out"
