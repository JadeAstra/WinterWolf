#!/bin/bash
# ML-DSA between ww and OpenSSL 3.5 (the projects' needs plan, part 7): certificates OpenSSL made read
# and checked by ww and ww's by OpenSSL, private keys both ways, and TLS 1.3 with ML-DSA certificates
# both ways (each end's client certificate too). Run from the repository's root with OpenSSL 3.5 or
# later on the PATH (WSL's has it):
#
#   bash tools/crypto/mldsa_interop.sh [ww]        (Linux: ./ww; Git Bash on Windows: build/clang/ww.exe)
#
# Each case prints PASS or FAIL; the end, the counts.
set -u
ww=${1:-./ww}
peer=tools/crypto/mldsa_interop.ww
work=$(mktemp -d)
if command -v cygpath >/dev/null; then work=$(cygpath -m "$work"); fi
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$work"' EXIT
export MSYS_NO_PATHCONV=1
port=${TLS_PORT:-47621}
passed=0
failed=0
case_() {  # name, then the output, which must start with OK (or hold the text given as $3)
  local want=${3:-^OK}
  if echo "$2" | grep -q -- "$want"; then passed=$((passed + 1)); echo "PASS $1"; else failed=$((failed + 1)); echo "FAIL $1: $2"; fi
}

# ---- OpenSSL's PKI: an ML-DSA-65 root, an ML-DSA-44 server, an ML-DSA-87 client ----
cat > "$work/ext.cnf" <<'EOF'
[req]
distinguished_name = dn
[dn]
[ca]
basicConstraints = critical, CA:TRUE
keyUsage = critical, keyCertSign, cRLSign
subjectKeyIdentifier = hash
[server]
basicConstraints = critical, CA:FALSE
keyUsage = critical, digitalSignature
extendedKeyUsage = serverAuth
subjectAltName = DNS:server.test, IP:127.0.0.1
[client]
basicConstraints = critical, CA:FALSE
keyUsage = critical, digitalSignature
extendedKeyUsage = clientAuth
EOF
o=$work/openssl
mkdir -p "$o"
openssl req -x509 -newkey ML-DSA-65 -nodes -keyout "$o/root.key" -out "$o/root.pem" -subj "/CN=OpenSSL ML-DSA Root" -days 30 \
  -config "$work/ext.cnf" -extensions ca 2>/dev/null
for who in server:ML-DSA-44 client:ML-DSA-87; do
  name=${who%%:*}; alg=${who##*:}
  openssl req -newkey $alg -nodes -keyout "$o/$name.key" -out "$o/$name.csr" -subj "/CN=$name.test" 2>/dev/null
  openssl x509 -req -in "$o/$name.csr" -CA "$o/root.pem" -CAkey "$o/root.key" -days 10 -extfile "$work/ext.cnf" -extensions $name \
    -out "$o/$name.pem" 2>/dev/null
done

# ---- ww's: an ML-DSA-87 root, an ML-DSA-65 server, an ML-DSA-44 client ----
w=$work/ww
case_ "ww makes its PKI" "$($ww $peer make "$w")"

# ---- Certificates and keys, both ways ----
case_ "ww checks OpenSSL's server certificate" "$($ww $peer check "$o/root.pem" "$o/server.pem" server.test)"
case_ "ww reads OpenSSL's ML-DSA-44 key" "$($ww $peer key "$o/server.key")" "OK ML-DSA-44 seed=true signs=true"
case_ "ww reads OpenSSL's ML-DSA-87 key" "$($ww $peer key "$o/client.key")" "OK ML-DSA-87 seed=true signs=true"
case_ "OpenSSL checks ww's server certificate" "$(openssl verify -CAfile "$w/root.pem" "$w/server.pem" 2>&1)" ": OK"
case_ "OpenSSL checks ww's client certificate" "$(openssl verify -CAfile "$w/root.pem" "$w/client.pem" 2>&1)" ": OK"
case_ "OpenSSL reads ww's ML-DSA-65 key" "$(openssl pkey -in "$w/server.key" -noout -text 2>&1 | head -1)" "ML-DSA-65"
case_ "OpenSSL signs with ww's key, ww's certificate checks it" \
  "$(echo hello > "$work/m"; openssl pkeyutl -sign -rawin -inkey "$w/server.key" -in "$work/m" -out "$work/sig" 2>&1 &&
     openssl x509 -in "$w/server.pem" -pubkey -noout > "$work/pub.pem" &&
     openssl pkeyutl -verify -rawin -pubin -inkey "$work/pub.pem" -in "$work/m" -sigfile "$work/sig" 2>&1)" "Signature Verified Successfully"

# ---- TLS 1.3: OpenSSL's server, ww's client (with ww's client certificate) ----
openssl s_server -accept $port -cert "$o/server.pem" -key "$o/server.key" -CAfile "$w/root.pem" -Verify 1 -tls1_3 -www -naccept 1 \
  > "$work/s_server.txt" 2>&1 &
sleep 1
case_ "ww's client to OpenSSL's server" "$($ww $peer connect $port "$o/root.pem" "$w/client.pem" "$w/client.key")" "OK tls13 .*peer=ML-DSA-44.* got=true"
wait
port=$((port + 1))

# ---- TLS 1.3: ww's server, OpenSSL's client (with OpenSSL's client certificate) ----
$ww $peer serve $port "$w/server.pem" "$w/server.key" "$o/root.pem" > "$work/ww_server.txt" 2>&1 &
sleep 2
out=$(echo | openssl s_client -connect 127.0.0.1:$port -servername server.test -CAfile "$w/root.pem" -verify_return_error -tls1_3 \
  -cert "$o/client.pem" -key "$o/client.key" 2>&1)
wait
case_ "OpenSSL's client checks ww's server" "$out" "Verification: OK"
case_ "OpenSSL's client saw an ML-DSA-65 signature" "$out" "[Pp]eer signature type: \(mldsa65\|ML-DSA-65\)"
case_ "ww's server took OpenSSL's ML-DSA-87 client certificate" "$(cat "$work/ww_server.txt")" "OK tls13 .*peer=ML-DSA-87"

echo "passed $passed, failed $failed"
[ $failed = 0 ]
