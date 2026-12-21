# Test data from other projects

What `tests/remote` holds, a folder of it to each heading below: all of it downloaded, none of it kept
in the repository (`.gitignore` leaves the folder out), so none of its licences ask anything of the
repository; each is named for whoever downloads it. `ww tools/tests/fetch.ww` fetches it, about
94 MB, from the fixed commits named below, each file checked against its SHA-256 in
`tools/tests/sources.json` (or its git object name, for wpt/); `ww tools/tests/fetch.ww --check` says what is missing. The test runner
stops at once, naming fetch.ww, while any of it is missing. New test data from another project goes
there, and into `sources.json` and this file, never into a commit. None of it is part of ww.exe.

## wycheproof/

Project Wycheproof's test vectors (https://github.com/C2SP/wycheproof, directory `testvectors_v1`),
unchanged: the ML-KEM (`mlkem_*`) and ML-DSA (`mldsa_*`) files at commit
c0cfeee0654850a5f407628a00381e6e685227cd, the rest at commit 65ca494727a52944c204441c860b039e6786b99b.
Read by `tests/crypto_vectors.ww`, `crypto_keys_vectors.ww`, `crypto_mlkem.ww` and
`crypto_mldsa_vectors.ww`. Licensed under the Apache License, Version 2.0, the same license as
WinterWolf (the `LICENSE` file at the root of this repository); the project has no NOTICE file.

fetch.ww makes two files from them, for `crypto_mldsa_vectors.ww`'s quick mode (WW_TEST_QUICK=1, under
GC stress): `mldsa_44_sign_seed_quick.json` and `mldsa_44_sign_noseed_quick.json`, the first case of
each kind (valid or not, given μ alone or the message, its randomness or none, its flags) in its group.

## acvp/

NIST's ACVP test vectors (https://github.com/usnistgov/ACVP-Server, commit
c719d09ba78c58c8a2083f0967c23fafb2e088bc), unchanged: `gen-val/json-files/<name>/internalProjection.json`
as `<name>.json`, for `ML-KEM-keyGen-FIPS203`, `ML-KEM-encapDecap-FIPS203`, `ML-DSA-keyGen-FIPS204`,
`ML-DSA-sigGen-FIPS204` and `ML-DSA-sigVer-FIPS204`. Read by `tests/crypto_mlkem.ww` and
`crypto_mldsa_vectors.ww`. Source: the National Institute of Standards and Technology; its notice is
at the end of this file.

## limbo/

x509-limbo's test cases (https://github.com/C2SP/x509-limbo, commit
b12423782a88abead01141fa6582254e3eb49e74): `limbo.json`, unchanged, and two files fetch.ww makes
from it, which `tests/certificates_limbo.ww` reads:

- `limbo_subset.json`: every case but bettertls's, leaving out those that need certificate
  revocation lists (which import Crypto does not check) or ML-DSA keys, and every 20th of
  bettertls's name-constraint cases (685 cases), with only the fields the test reads.
- `limbo_quick.json`: every 15th case of the subset and five chosen ones (51 in all), for the test's
  quick mode (WW_TEST_QUICK=1, under GC stress).

Licensed under the Apache License, Version 2.0, the same license as WinterWolf.

## snippy_scripts/

The 173 real scripts Snippy's tests run (`tests/snippy_scripts*.ww`; the Snippy plan, part 5.5):
from TheAlgorithms/Python (https://github.com/TheAlgorithms/Python, commit
30507bbe41397065728167fb09aa820f9fce8dc7), under the MIT licence (`LICENSE-TheAlgorithms.md`, fetched too), and
CPython's Tools/demo (https://github.com/python/cpython, commit
070a348bc88659485374e934ad07fee40d625589), under the Python Software Foundation licence
(`LICENSE-Python.txt`, fetched too). Unchanged, but for seven that have `\r\n` line ends there, kept with `\n`.
Which program is which file there, and why each was picked, is in
`tests/snippy_programs/scripts/SOURCES.md`; what CPython gives for each (`.out`, `.err`) is kept
there too, in the repository.

## test262/

ECMAScript's conformance suite (https://github.com/tc39/test262, commit
e6c3a0141f64e746b0df54f69dba7cd17791337f), unchanged: the whole repository, fetched as GitHub's
.tar.gz of that commit (9,655,391 bytes) and unpacked by fetch.ww (std's `Tar` and `Gzip`), 57,437
files. Not read by the suite: `tools/lykos/test262.ww` measures Lykos's reader (a JavaScript-like
language's; the Lykos plan, part J1) on it, so the test runner does not wait for it. Under the BSD
3-clause licence, its `LICENSE` file.

## javascript-algorithms/

Algorithms and data structures written for JavaScript, each with Jest's tests
(https://github.com/trekhleb/javascript-algorithms, commit
85293e3e2b88f4d2ce330d956b139cf628aa1e82), unchanged: the whole repository, fetched as GitHub's
.tar.gz of that commit (7,561,436 bytes) and unpacked by fetch.ww. The real scripts of the Lykos
plan's J5: `tests/lykos_scripts.ww` and its parts run every test of `src` with Lykos, through
`tools/lykos/scripts.ww` (which names each import's file) and our own Jest-like runner
(`tests/lykos_scripts/jestlike.mjs`), against what Node 26 gave the same files. Under the MIT
licence, its `LICENSE` file.

## lodash/

`lodash.js`, Lodash 4.17.21 as npm gives it (https://cdn.jsdelivr.net/npm/lodash@4.17.21/lodash.js,
544,098 bytes, unchanged): a large library's sources, 17,000 lines, for the Lykos plan's J6, a
page's worth of script started in a time measured against Node's (`bench/lykos/start.ww`). Under
the MIT licence, which the file carries at its head.

## lykos/

Made here, not downloaded, and not fetchable by fetch.ww: what acorn (ESTree's reference reader,
acorn 8.19.0 from https://registry.npmjs.org/acorn/-/acorn-8.19.0.tgz, MIT licence) and V8 (Node.js
v26.15.0's engine, https://nodejs.org/dist/v26.15.0/) make of each file `tools/lykos/test262.ww`
reads, made by `tools/lykos/reference.mjs` in WSL:

- `test262-acorn.jsonl`: for each test262 file and each way it is read (a sloppy script, a strict
  one, a module), the SHA-256 of acorn's tree as the tools dump it, or acorn's and V8's messages
  where they refuse it (103,899 lines).
- `corpus/npm/`: npm 11 as it comes inside Node.js v26.15.0's Linux tarball (`lib/node_modules/npm`,
  1,127 .js, .mjs and .cjs files, Artistic License 2.0 and its packages' own licences): real code,
  read as CommonJS or as modules as its package.json files say.
- `corpus-acorn.jsonl`: the same for the corpus.

To make them again (Node.js and acorn unpacked in WSL, test262 fetched):

    node --experimental-vm-modules tools/lykos/reference.mjs <acorn>/dist/acorn.mjs test262 tests/remote/test262 tests/remote/lykos/test262-acorn.jsonl
    node --experimental-vm-modules tools/lykos/reference.mjs <acorn>/dist/acorn.mjs corpus tests/remote/lykos/corpus tests/remote/lykos/corpus-acorn.jsonl

## ucd-16.0.0/

Seven files of the Unicode Character Database 16.0.0 (https://www.unicode.org/Public/16.0.0/ucd/),
unchanged: `CaseFolding.txt`, `DerivedCoreProperties.txt`, `NameAliases.txt`, `NamedSequences.txt`,
`PropList.txt`, `SpecialCasing.txt` and `UnicodeData.txt`. WinterWolf's tables were made from them
until Unicode 17 (2026-12-11); kept to see what changed. Under the Unicode License v3,
`LICENSE-Unicode.txt` at the root of this repository.

## ucd-17.0.0/

Files of the Unicode Character Database 17.0.0 (https://www.unicode.org/Public/17.0.0/ucd/),
unchanged; `tools/tests/sources.json` lists them. WinterWolf's own tables, which are kept, are made
from them: `tools/unicode/make.ww` and `make_names.ww` make `src/unicode_data.inc` and
`src/unicode_names.inc`, `make_text.ww` makes `src/text/text_unicode.inc` (scripts, direction,
joining, clusters and the kinds of letters in the Indic and other scripts, which the text engine
shapes by), and `tools/lykos/regexp-names.ww` the names a Lykos regular expression's `\p{...}`
may give, from `PropertyAliases.txt` and `PropertyValueAliases.txt`. `tools/shaping/make_font.py`
makes a test font from two. Two are read by a test: `BidiCharacterTest.txt` and
`auxiliary/GraphemeBreakTest.txt`, by `tests/text_direction.ww`. Under the Unicode License v3,
`LICENSE-Unicode.txt` at the root of this repository.

## cldr-48/

Two files of the Unicode Common Locale Data Repository, release 48
(https://github.com/unicode-org/cldr, tag release-48), unchanged: `common/supplemental/metaZones.xml`,
which time zone keeps which metazone over which years, and `common/main/en.xml`, the English names.
`tools/lykos/zone-names.ww` makes `lib/Lykos/Runtime/ZoneNames.ww` from them: the names a Lykos
date's text gives its zone ("Eastern Standard Time"), as V8 has them through ICU. Under the Unicode
License v3, `LICENSE-Unicode.txt` at the root of this repository.

## wpt/

Part of the web platform's tests (https://github.com/web-platform-tests/wpt, commit
e7182c5f3f3c03a649b93c1c91bec2bfe27832c9), unchanged: 1,837 files, about 6.5 MB, of the folders
that test what Lykos's pages give (the Lykos plan, J7) and the files those tests load:
`dom/events`, `dom/abort`, `xhr`, `fetch/api`, `url`, `webstorage`, `hr-time`, `user-timing`,
`html/webappapis/atob`, `html/webappapis/timers`, `html/webappapis/scripting/processing-model-2`,
`html/browsers/history/the-location-interface`, `html/browsers/history/the-history-interface`,
`resources`, `common`, `fetch/data-urls/resources`, `mimesniff/mime-types/resources`, and nine
files of `interfaces` (`dom`, `fetch`, `hr-time`, `html`, `performance-timeline`,
`referrer-policy`, `url`, `user-timing` and `xhr.idl`). The repository is too big to fetch whole,
so `tools/tests/wpt-files.txt` lists each file with its git object name, made from GitHub's trees
of that commit; fetch.ww downloads each from raw.githubusercontent.com and checks it against that
name. Not read by the suite: `tools/lykos/wpt.ww` runs them, each test in a page of its own, in a
sandbox. Under the 3-Clause BSD License, the repository's `LICENSE.md` at that commit.

## NIST's notice

The ACVP-Server repository's notice, kept intact as it asks:



NIST-developed software is provided by NIST as a public service. You may use, copy, and distribute copies of the software in any medium, provided that you keep intact this entire notice. You may improve, modify, and create derivative works of the software or any portion of the software, and you may copy and distribute such modifications or works. Modified works should carry a notice stating that you changed the software and should note the date and nature of any such change. Please explicitly acknowledge the National Institute of Standards and Technology as the source of the software. 

NIST-developed software is expressly provided "AS IS." NIST MAKES NO WARRANTY OF ANY KIND, EXPRESS, IMPLIED, IN FACT, OR ARISING BY OPERATION OF LAW, INCLUDING, WITHOUT LIMITATION, THE IMPLIED WARRANTY OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, NON-INFRINGEMENT, AND DATA ACCURACY. NIST NEITHER REPRESENTS NOR WARRANTS THAT THE OPERATION OF THE SOFTWARE WILL BE UNINTERRUPTED OR ERROR-FREE, OR THAT ANY DEFECTS WILL BE CORRECTED. NIST DOES NOT WARRANT OR MAKE ANY REPRESENTATIONS REGARDING THE USE OF THE SOFTWARE OR THE RESULTS THEREOF, INCLUDING BUT NOT LIMITED TO THE CORRECTNESS, ACCURACY, RELIABILITY, OR USEFULNESS OF THE SOFTWARE.

You are solely responsible for determining the appropriateness of using and distributing the software and you assume all risks associated with its use, including but not limited to the risks and costs of program errors, compliance with applicable laws, damage to or loss of data, programs or equipment, and the unavailability or interruption of operation. This software is not intended to be used in any situation where a failure could cause risk of injury or damage to property. The software developed by NIST employees is not subject to copyright protection within the United States.

