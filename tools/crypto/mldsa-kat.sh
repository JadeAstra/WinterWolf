#!/bin/bash
# Known answers for ML-DSA from OpenSSL 3.5: keys from seeds, their PKCS#8 (seed and expanded key), and
# deterministic signatures (empty context and "ctx"), as JSON on stdout.
set -e
D=$(mktemp -d)
cd $D
first=1
echo '{"openssl": "'"$(openssl version)"'", "cases": ['
for level in 44 65 87; do
  for n in 1 2 3; do
    seed=$(printf "ww-mldsa-$level-$n" | openssl dgst -sha256 -hex | sed 's/.*= //')
    openssl genpkey -algorithm ML-DSA-$level -pkeyopt hexseed:$seed -out key.pem 2>/dev/null
    openssl pkey -in key.pem -outform DER -out key.der
    openssl pkey -in key.pem -pubout -outform DER -out pub.der
    case $n in
      1) printf "x" > msg ;;
      2) printf "abc" > msg ;;
      3) printf "ww-message-$level" | openssl dgst -sha512 -binary > msg; cat msg msg msg msg > m4; mv m4 msg ;;
    esac
    openssl pkeyutl -sign -rawin -inkey key.pem -in msg -out sig0 -pkeyopt deterministic:1
    openssl pkeyutl -sign -rawin -inkey key.pem -in msg -out sig1 -pkeyopt deterministic:1 -pkeyopt hexcontext-string:637478
    openssl pkeyutl -verify -rawin -pubin -inkey pub.der -keyform DER -in msg -sigfile sig0 >/dev/null
    [ $first = 1 ] || echo ','
    first=0
    printf '{"level": %s, "seed": "%s", "pkcs8": "%s", "spki": "%s", "message": "%s", "signature": "%s", "signatureCtx": "%s"}' \
      $level $seed $(xxd -p key.der | tr -d '\n') $(xxd -p pub.der | tr -d '\n') "$(xxd -p msg | tr -d '\n')" $(xxd -p sig0 | tr -d '\n') $(xxd -p sig1 | tr -d '\n')
  done
done
echo ']}'
rm -rf $D
