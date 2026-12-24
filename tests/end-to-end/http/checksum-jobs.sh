#!/bin/sh

# A checksum program for a file with the name <seconds>-<checksum>: sleep for
# the given time, then print the checksum.
name=${1##*/}
sleep "${name%%-*}"
echo "${name#*-}"
