#!/usr/bin/env bash
# Follow the board console in this terminal and append it to a log file that
# others (e.g. Claude) can read. Survives power cycles: waits for the port to
# come back. Pauses while the pause file exists, so a flash can use the port:
#   touch ~/.serial-log.pause   # before flashing
#   rm ~/.serial-log.pause      # after
#
# Usage: serial-log.sh [device] [baud]     (defaults: /dev/ttyACM0 115200)
# Log:   $SERIAL_LOG (default ~/serial.log)

DEV=${1:-/dev/ttyACM0}
BAUD=${2:-115200}
LOG=${SERIAL_LOG:-$HOME/serial.log}
PAUSE=$HOME/.serial-log.pause

echo "serial-log: $DEV @ $BAUD -> $LOG (pause: touch $PAUSE)" >&2

while true; do
	if [ -e "$PAUSE" ] || [ ! -e "$DEV" ]; then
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
