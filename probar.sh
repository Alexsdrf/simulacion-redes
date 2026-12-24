#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/techcare" "$tmp/video.txt" "$tmp/tickets.txt"; rmdir "$tmp"' EXIT
libs=$(pkg-config --cflags --libs ns3-core ns3-csma ns3-applications ns3-internet ns3-point-to-point ns3-traffic-control)
g++ -std=c++20 ./*.cc -o "$tmp/techcare" $libs
"$tmp/techcare" --tickets=0 --llamadas=1 --replicas=1 > "$tmp/video.txt"
"$tmp/techcare" --tickets=1 --llamadas=0 --replicas=1 > "$tmp/tickets.txt"
grep -q 'sentido=subida' "$tmp/video.txt"
grep -q 'sentido=bajada' "$tmp/video.txt"
grep -qi 'TTFB' "$tmp/tickets.txt"
cat "$tmp/video.txt" "$tmp/tickets.txt"
