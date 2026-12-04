#!/bin/bash
# Certificates WinterWolf makes (Certificate.make, the projects' needs plan, part 1), checked by
# OpenSSL: read whole (x509 -text), each chain verified for its purpose, host and address, what must
# be refused refused; then TLS both ways with them, client certificates from the program's own CA
# too, and TrustStore.none against an expired and a self-signed server. Run from the repository's
# root, with OpenSSL 3 on the PATH:
#
#   bash tools/crypto/make_interop.sh [ww] [kinds]     (Git Bash on Windows: build/clang/ww.exe; Linux: ./ww)
#
# kinds: the keys to try, "p256 p384 ed25519 rsa" unless given. Each case prints PASS or FAIL; the
# end, the counts.
set -u
ww=${1:-build/clang/ww.exe}
kinds=${2:-p256 p384 ed25519 rsa}
peer=tools/crypto/tls_peer.ww
work=$(mktemp -d)
if command -v cygpath >/dev/null; then work=$(cygpath -m "$work"); fi
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$work"' EXIT
export MSYS_NO_PATHCONV=1
port=${TLS_PORT:-47711}
passed=0
failed=0

check() { # name, pattern, output
  if echo "$3" | grep -qE "$2"; then
    passed=$((passed + 1)); echo "PASS $1"
  else
    failed=$((failed + 1)); echo "FAIL $1"; echo "$3" | grep -E "REFUSED|tls1[23] |error|alert|verif" | sed 's/^/    /' | head -8
  fi
}
wait_log() { # file, the line that says the server is listening
  for i in $(seq 1 100); do
    grep -q "$2" "$1" 2>/dev/null && return 0
    sleep 0.1
  done
}
# ww as the client against s_server showing NAME's certificate and the chain; ww's options after "--".
client_case() { # name, pattern, cert name, s_server options..., --, client options...
  local name=$1 pattern=$2 cert=$3; shift 3
  local server=() client=()
  while [ $# -gt 0 ] && [ "$1" != "--" ]; do server+=("$1"); shift; done
  [ $# -gt 0 ] && shift
  client=("$@")
  port=$((port + 1))
  openssl s_server -accept 127.0.0.1:$port -naccept 1 -www -cert "$dir/$cert.pem" -key "$dir/$cert.key" -cert_chain "$dir/chain.pem" "${server[@]}" >"$dir/server.log" 2>&1 &
  local pid=$!
  wait_log "$dir/server.log" ACCEPT
  local out
  out=$("$ww" $peer client 127.0.0.1 $port server.test "$dir/root.pem" --send 'GET / HTTP/1.0\r\n\r\n' "${client[@]}" 2>&1)
  kill $pid 2>/dev/null; wait $pid 2>/dev/null
  check "$name" "$pattern" "$out"
}
# s_client against ww serving NAME's p12 (key and chain).
server_case() { # name, pattern, p12 name, server options..., --, s_client options...
  local name=$1 pattern=$2 p12=$3; shift 3
  local server=() client=()
  while [ $# -gt 0 ] && [ "$1" != "--" ]; do server+=("$1"); shift; done
  [ $# -gt 0 ] && shift
  client=("$@")
  port=$((port + 1))
  "$ww" $peer server $port "$dir/$p12.p12" pw "${server[@]}" >"$dir/peer.log" 2>&1 &
  local pid=$!
  wait_log "$dir/peer.log" "listening on"
  local out
  out=$(printf 'GET / HTTP/1.0\r\n\r\n' | openssl s_client -connect 127.0.0.1:$port -servername server.test -CAfile "$dir/root.pem" \
        -verify_return_error -verify_hostname server.test -ign_eof "${client[@]}" 2>&1)
  wait $pid 2>/dev/null
  check "$name" "$pattern" "$out $(cat "$dir/peer.log")"
}
verify() { # name, pattern, verify options...
  local name=$1 pattern=$2; shift 2
  check "$name" "$pattern" "$(openssl verify -CAfile "$dir/root.pem" "$@" 2>&1)"
}

for kind in $kinds; do
  dir="$work/$kind"
  mkdir -p "$dir"
  echo "---- $kind: $("$ww" tools/crypto/make_pki.ww "$dir" $kind 2>&1) ----"
  for n in root ca server client serveronly expired stranger; do
    check "$kind $n read by x509" "Certificate:" "$(openssl x509 -in "$dir/$n.pem" -noout -text 2>&1)"
  done
  text=$(openssl x509 -in "$dir/server.pem" -noout -text 2>&1)
  check "$kind server's names" "DNS:server.test, IP Address:127.0.0.1" "$text"
  check "$kind server's key usage" "Digital Signature" "$text"
  check "$kind server's purposes" "TLS Web Server Authentication, TLS Web Client Authentication" "$text"
  check "$kind root a CA" "CA:TRUE" "$(openssl x509 -in "$dir/root.pem" -noout -text 2>&1)"
  check "$kind CA's path length" "CA:TRUE, pathlen:0" "$(openssl x509 -in "$dir/ca.pem" -noout -text 2>&1)"
  check "$kind subject as written" "subject=CN=Make Interop CA, O=WinterWolf, C=NL|subject=C=NL, O=WinterWolf, CN=Make Interop CA" "$(openssl x509 -in "$dir/ca.pem" -noout -subject 2>&1)"
  # Key identifiers: each certificate's authority key id is its issuer's subject key id.
  ski=$(openssl x509 -in "$dir/ca.pem" -noout -ext subjectKeyIdentifier 2>/dev/null | tail -1 | tr -d ' ')
  aki=$(openssl x509 -in "$dir/server.pem" -noout -ext authorityKeyIdentifier 2>/dev/null | tail -1 | tr -d ' ' | sed 's/^keyid://')
  check "$kind key identifiers chain" "^$ski\$" "$aki"
  verify "$kind CA verifies" "ca.pem: OK" "$dir/ca.pem"
  verify "$kind server verifies for servers" "server.pem: OK" -untrusted "$dir/chain.pem" -purpose sslserver -verify_hostname server.test "$dir/server.pem"
  verify "$kind server verifies for its address" "server.pem: OK" -untrusted "$dir/chain.pem" -purpose sslserver -verify_ip 127.0.0.1 "$dir/server.pem"
  verify "$kind client verifies for clients" "client.pem: OK" -untrusted "$dir/chain.pem" -purpose sslclient "$dir/client.pem"
  verify "$kind refused: another name" "hostname mismatch" -untrusted "$dir/chain.pem" -verify_hostname other.test "$dir/server.pem"
  verify "$kind refused: server-only as a client" "unsuitable certificate purpose" -untrusted "$dir/chain.pem" -purpose sslclient "$dir/serveronly.pem"
  verify "$kind refused: expired" "certificate has expired" -untrusted "$dir/chain.pem" "$dir/expired.pem"
  verify "$kind refused: signed by itself" "self-signed certificate|unable to get local issuer" "$dir/stranger.pem"
  verify "$kind refused: no CA between" "unable to get local issuer" "$dir/server.pem"

  echo "---- $kind: ww as the client, OpenSSL as the server ----"
  client_case "$kind chain from the own root" "tls13 .*peer=2 .*200 ok" server
  client_case "$kind client certificate from the own CA" "tls13 .*200 ok" server -Verify 1 -verify_return_error -CAfile "$dir/root.pem" -- --identity "$dir/client.p12" pw
  client_case "$kind 1.2 client certificate from the own CA" "tls12 .*200 ok" server -tls1_2 -Verify 1 -verify_return_error -CAfile "$dir/root.pem" -- --identity "$dir/client.p12" pw
  client_case "$kind refused by OpenSSL: a server-only certificate as a client" "REFUSED" server -Verify 1 -verify_return_error -CAfile "$dir/root.pem" -- --identity "$dir/serveronly.p12" pw
  client_case "$kind refused: expired" "REFUSED: .*expired" expired
  client_case "$kind refused: signed by itself" "REFUSED: .*not trusted" stranger
  client_case "$kind TrustStore.none: expired" "tls13 .*200 ok" expired -- --trust-none
  client_case "$kind TrustStore.none: signed by itself, another name" "tls13 .*200 ok" stranger -- --trust-none --name elsewhere.test

  echo "---- $kind: OpenSSL as the client, ww as the server ----"
  server_case "$kind chain from the own root" "Verify return code: 0 \(ok\)" server
  server_case "$kind 1.2 chain from the own root" "Verify return code: 0 \(ok\)" server -- -tls1_2
  server_case "$kind client certificate from the own CA" "tls13 .*peer=2" server --client-auth required "$dir/root.pem" -- -cert "$dir/client.pem" -key "$dir/client.key" -cert_chain "$dir/chain.pem"
  server_case "$kind refused: a server-only certificate as a client" "REFUSED: .*clientAuth" server --client-auth required "$dir/root.pem" -- -cert "$dir/serveronly.pem" -key "$dir/serveronly.key" -cert_chain "$dir/chain.pem"
  server_case "$kind refused by OpenSSL: expired" "certificate has expired" expired
done

echo "---- $passed passed, $failed failed ----"
[ $failed = 0 ]
