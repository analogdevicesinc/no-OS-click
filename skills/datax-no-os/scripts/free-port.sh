#!/usr/bin/env bash
# Free the board's serial port for an IIO client (iio_info, iio_attr, Scopy).
# An IIO app's UART carries the IIO protocol, so nothing else may read it.
#
# Usage: free-port.sh <port>      e.g. free-port.sh /dev/ttyACM0
#   1. Pauses `serial-log` by creating ~/.serial-log.pause (serial-log lets go of the port within a
#      second and keeps waiting; its window stays open).
#   2. Waits for the port to be free. Anything still holding it that is a plain serial reader
#      (cat, tio, picocom, minicom, screen, a stray serial-log) is closed.
#   3. Prints "port free" (exit 0), or what still holds the port (exit 1).
# To get the console back afterwards (a console app, not an IIO app): rm -f ~/.serial-log.pause
set -u

PORT=${1:-}
[ -n "$PORT" ] || { echo "usage: free-port.sh <port>" >&2; exit 2; }
PORT=$(readlink -f -- "$PORT")
PAUSE=$HOME/.serial-log.pause

touch "$PAUSE"

holders() { fuser "$PORT" 2>/dev/null | tr -s ' ' '\n' | grep -E '^[0-9]+$' || true; }

for _ in $(seq 10); do
	[ -z "$(holders)" ] && { echo "port free ($PORT; serial-log paused: rm -f $PAUSE to resume it)"; exit 0; }
	sleep 0.5
done

# Still held: close plain serial readers, nothing else.
for pid in $(holders); do
	cmd=$(ps -o comm= -p "$pid" 2>/dev/null)
	case "$cmd" in
	cat|tio|picocom|minicom|screen|serial-log*)
		echo "closing $cmd (pid $pid)" >&2
		kill "$pid" 2>/dev/null ;;
	esac
done
sleep 1
left=$(holders)
if [ -z "$left" ]; then
	echo "port free ($PORT; serial-log paused: rm -f $PAUSE to resume it)"
	exit 0
fi
for pid in $left; do echo "still held by pid $pid: $(ps -o args= -p "$pid" 2>/dev/null)" >&2; done
exit 1
