#!/usr/bin/env bash
# Follow the board console in this terminal and append it to a log file that
# others (e.g. Claude) can read. Survives power cycles: waits for the port to
# come back. Pauses while the pause file exists, so a flash can use the port:
#   touch ~/.serial-log.pause   # before flashing
#   rm ~/.serial-log.pause      # after
#
# Usage: serial-log.sh [device|auto] [baud]     (defaults: auto, 115200)
#   No device (or "auto"): finds the board's serial port by itself. With several USB serial
#   ports it takes the one plugged in last, and it looks again whenever the port goes away.
#   Give a device (for example /dev/ttyACM1) only to pick one of two boards yourself.
# Log:   $SERIAL_LOG (default ~/serial.log)

ARG=${1:-auto}
BAUD=${2:-115200}
LOG=${SERIAL_LOG:-$HOME/serial.log}
PAUSE=$HOME/.serial-log.pause

AUTO=0
DEV=""
if [ "$ARG" = auto ]; then AUTO=1; else DEV=$ARG; fi

# The USB serial port plugged in last: the newest link in /dev/serial/by-id, else the newest
# /dev/ttyACM* or /dev/ttyUSB*.
find_port() {
	local l t best=0 port=""
	for l in /dev/serial/by-id/*; do
		[ -L "$l" ] || continue
		t=$(stat -c %Y -- "$l" 2>/dev/null) || continue
		if [ "$t" -ge "$best" ]; then
			best=$t
			port=$(readlink -f -- "$l")
		fi
	done
	[ -n "$port" ] || port=$(ls -t /dev/ttyACM* /dev/ttyUSB* 2>/dev/null | head -1)
	printf '%s' "$port"
}

if [ "$AUTO" = 1 ]; then
	echo "serial-log: looking for the board's serial port (log: $LOG, pause: touch $PAUSE)" >&2
else
	echo "serial-log: $DEV @ $BAUD -> $LOG (pause: touch $PAUSE)" >&2
fi

while true; do
	if [ "$AUTO" = 1 ] && { [ -z "$DEV" ] || [ ! -e "$DEV" ]; }; then
		new=$(find_port)
		if [ -n "$new" ] && [ "$new" != "$DEV" ]; then
			echo "serial-log: using $new @ $BAUD" >&2
		fi
		DEV=$new
	fi
	if [ -e "$PAUSE" ] || [ -z "$DEV" ] || [ ! -e "$DEV" ]; then
		sleep 0.5
		continue
	fi
	if ! stty -F "$DEV" "$BAUD" raw -echo clocal -hupcl 2>/dev/null; then
		sleep 0.5
		continue
	fi
	cat "$DEV" &
	pid=$!
	while kill -0 "$pid" 2>/dev/null; do
		if [ -e "$PAUSE" ] || [ ! -e "$DEV" ]; then
			kill "$pid" 2>/dev/null
			break
		fi
		sleep 0.3
	done
	wait "$pid" 2>/dev/null
done | tee -a "$LOG"
