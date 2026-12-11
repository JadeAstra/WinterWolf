# Decoding with surrogatepass: a surrogate half alone read as itself, anything else an error.
cases = [(b"\xed\xa0\x80", "utf-8"), (b"a\xed\xb0\x80b", "utf-8"), (b"\xed\xa0", "utf-8"), (b"\xff", "utf-8"), (b"\xc3", "utf-8"),
         (b"\x00\xd8", "utf-16-le"), (b"\x00\xd8a\x00", "utf-16-le"), (b"\x00\xdc", "utf-16-le"), (b"\xd8\x00", "utf-16-be"), (b"\x00\xd8\x00", "utf-16-le"),
         (b"\x00\xd8\x00\x00", "utf-32-le"), (b"\x00\x00\x11\x00", "utf-32-le"), (b"\x80", "ascii"), (b"\xff\xfe\x00\xd8", "utf-16"),
         (b"\xf0\x9f\x98", "utf-8"), (b"\xed\xa0\x80\xed\xb0\x80", "utf-8")]
for b, enc in cases:
    try:
        print(enc, repr(b.decode(enc, "surrogatepass")))
    except Exception as e:
        print(enc, type(e).__name__, e)
