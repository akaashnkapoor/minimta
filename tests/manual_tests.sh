#!/usr/bin/env bash

HOST=127.0.0.1
PORT=2525

run() {
    echo "=== $1"
    echo "    Expect: $2"
    printf "$3" | ncat -C "$HOST" "$PORT"
    echo
}

run "Three lines in one packet" "three echoes / replies" \
    'NOOP\r\nNOOP\r\nNOOP\r\nQUIT\r\n'

run "Lowercase command" "250 then 221" \
    'ehlo test\r\nquit\r\n'

run "EHLO without argument" "501" \
    'EHLO\r\nQUIT\r\n'

run "MAIL before EHLO" "503" \
    'MAIL FROM:<a@example.com>\r\nQUIT\r\n'

run "NUL byte in command" "500" \
    'NO\0OP\r\nQUIT\r\n'

echo "=== Line at limit (998 chars + CRLF)"
echo "    Expect: accepted"
(head -c 998 /dev/zero | tr '\0' 'A'; printf '\r\nQUIT\r\n') | ncat -C "$HOST" "$PORT"