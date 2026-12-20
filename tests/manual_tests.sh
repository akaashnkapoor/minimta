#!/usr/bin/env bash
# Set the MAX_MESSAGE to 100 for running tests. 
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

run "DATA basic with dot-stuffing" \
    "250, 250, 250, 354, 250 (log: dot removed), 221" \
    'EHLO test\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\nSubject: hi\r\n\r\n..starts with a dot\r\n.\r\nQUIT\r\n'

run "QUIT inside message is content" \
    "250, 250, 250, 354, 250, 221 (only one 221, at the end)" \
    'EHLO test\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\nQUIT\r\nhello\r\n.\r\nQUIT\r\n'

run "DATA before RCPT" \
    "250, 250, 503, 221" \
    'EHLO test\r\nMAIL FROM:<a@example.com>\r\nDATA\r\nQUIT\r\n'

run "Two messages on one connection" \
    "250, then 250 250 354 250 twice, then 221" \
    'EHLO test\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\nfirst\r\n.\r\nMAIL FROM:<c@example.com>\r\nRCPT TO:<d@example.com>\r\nDATA\r\nsecond\r\n.\r\nQUIT\r\n'

run "Empty message" \
    "250, 250, 250, 354, 250, 221" \
    'EHLO test\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\n.\r\nQUIT\r\n'

run "Line ending with a period is not the end" \
    "250, 250, 250, 354, 250, 221 (log shows both lines)" \
    'EHLO test\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\nend of message.\r\nstill here\r\n.\r\nQUIT\r\n'

echo "=== Line at limit (998 chars + CRLF)"
echo "    Expect: accepted"
(head -c 998 /dev/zero | tr '\0' 'A'; printf '\r\nQUIT\r\n') | ncat -C "$HOST" "$PORT"

echo "=== Message over MAX_MESSAGE, then a normal one"
echo "    Expect: ... 354, 552, then 250 250 354 250 for the second message, 221"
{
  printf 'EHLO test\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\n'
  for i in $(seq 1 20); do printf 'this is line %d of a long message\r\n' "$i"; done
  printf '.\r\nMAIL FROM:<a@example.com>\r\nRCPT TO:<b@example.com>\r\nDATA\r\nsmall\r\n.\r\nQUIT\r\n'
} | ncat -C 127.0.0.1 2525