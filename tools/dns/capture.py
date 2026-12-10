# Asks the system's name server (the first in /etc/resolv.conf) each question below, by UDP and
# again by TCP where the answer comes back truncated, and prints each answer as
# "name type hex", for tests/dns_messages.ww: real servers' messages, their compression and all.
# Run once by hand (python3 tools/dns/capture.py > messages.txt); the test holds what it printed.
import random, socket, struct, sys

QUESTIONS = [("gmail.com", 15), ("google.com", 16), ("ietf.org", 6), ("ietf.org", 2), ("google.com", 257),
             ("_imaps._tcp.gmail.com", 33), ("8.8.8.8.in-addr.arpa", 12), ("www.github.com", 1), ("ietf.org", 28),
             ("_25._tcp.mail.ietf.org", 52), ("ietf.org", 48), ("nonexistent.example", 1), ("wikipedia.org", 1),
             ("_dmarc.gmail.com", 16)]

def server():
    for line in open("/etc/resolv.conf"):
        parts = line.split()
        if len(parts) >= 2 and parts[0] == "nameserver":
            return parts[1]
    sys.exit("no nameserver in /etc/resolv.conf")

def query(name, qtype, dnssec):
    out = struct.pack(">HHHHHH", random.randrange(65536), 0x0100, 1, 0, 0, 1)
    for label in name.split("."):
        out += bytes([len(label)]) + label.encode()
    out += b"\0" + struct.pack(">HH", qtype, 1)
    out += b"\0" + struct.pack(">HHIH", 41, 1232, 0x8000 if dnssec else 0, 0)
    return out

ns = server()
for name, qtype in QUESTIONS:
    q = query(name, qtype, qtype in (48, 52))
    udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    udp.settimeout(5)
    udp.sendto(q, (ns, 53))
    answer, _ = udp.recvfrom(65535)
    if answer[2] & 2:
        tcp = socket.create_connection((ns, 53), 5)
        tcp.sendall(struct.pack(">H", len(q)) + q)
        size = struct.unpack(">H", tcp.recv(2))[0]
        answer = b""
        while len(answer) < size:
            answer += tcp.recv(size - len(answer))
    print(name, qtype, answer.hex())
