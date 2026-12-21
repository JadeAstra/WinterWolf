#!/bin/bash
# Makes the test cases of shaping: what HarfBuzz answers for random text of each script.
#
#   make_cases.sh ours font.ttf count      the scripts of make_font.py's font: shaping.txt
#   make_cases.sh windows fonts count      the fonts of a Windows, in the folder: shaping_windows.txt
#
# shaping.txt is made twice: with the font of every character, and again with the smaller one
# that make_font.py then makes from the cases, which numbers its glyphs differently.
compare=$(bash "$(dirname "$0")/build.sh" | tail -1) || exit 1
right=" Nkoo Adlm Khar Mand Mani Phlp Sogd Sogo Elym Chrs Rohg Yezi Ougr Gara Sidt Hebr Arab Syrc "
cases() { # font index script count seed
  r=0; case "$right" in *" $3 "*) r=1;; esac
  if [ -n "$name" ]; then echo "# $name $2 $(stat -c %s "$1") $3 $r"; else echo "# $3 $r"; fi
  DUMP=1 "$compare" "$1" "$2" "$3" "$r" "$4" "$5" 7
}
if [ "$1" = ours ]; then
  for s in Adlm Ahom Arab Bali Batk Beng Berf Bhks Brah Bugi Buhd Cakm Cham Chrs Deva Diak Dogr Dupl Elym Gong Gonm Gran Gujr Gukh Guru Hano Hebr Java Kali Kawi Khar \
           Khmr Khoj Knda Krai Kthi Lana Laoo Lepc Limb Mahj Maka Mand Mani Marc Mlym Modi Mong Mtei Mymr Nand Newa Nkoo Orya Ougr Phag Phlp Rjng Rohg Saur Shrd Sidd \
           Sidt Sind Sinh Sogd Sogo Soyo Sund Sylo Syrc Tagb Takr Tale Taml Tavt Tayo Telu Tfng Tglg Thai Tibt Tirh Tnsa Tutg Yezi Zanb; do cases "$2" 0 $s $3 9; done
else
  for f in segoeui.ttf:Latn segoeui.ttf:Cyrl segoeui.ttf:Grek segoeui.ttf:Hebr segoeui.ttf:Arab arial.ttf:Latn arial.ttf:Hebr arial.ttf:Arab times.ttf:Latn times.ttf:Arab \
           calibri.ttf:Latn consola.ttf:Latn LeelaUIb.ttf:Thai LeelaUIb.ttf:Laoo LeelaUIb.ttf:Khmr LeelaUIb.ttf:Bugi tahoma.ttf:Thai seguihis.ttf:Syrc Nirmala.ttc:Deva \
           Nirmala.ttc:Beng Nirmala.ttc:Guru Nirmala.ttc:Gujr Nirmala.ttc:Orya Nirmala.ttc:Taml Nirmala.ttc:Telu Nirmala.ttc:Knda Nirmala.ttc:Mlym Nirmala.ttc:Sinh \
           mmrtext.ttf:Mymr himalaya.ttf:Tibt javatext.ttf:Java ebrima.ttf:Nkoo ebrima.ttf:Adlm ebrima.ttf:Tfng ebrima.ttf:Ethi monbaiti.ttf:Mong phagspa.ttf:Phag; do
    name=${f%%:*}; cases "$2/$name" 0 ${f##*:} $3 9
  done
fi
