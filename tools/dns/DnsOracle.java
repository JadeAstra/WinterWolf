// JadesDomain's own reader of DNS messages (C:\Users\sciss\IdeaProjects\JadesDomain, built with
// ./gradlew installDist), as the oracle for WinterWolf's DnsMessage: for each line "label hex" of
// the file named, the message's records as dnsread.ww prints them, then (with "write <out>")
// the message as JadesDomain writes it again, uncompressed, "label hex" to <out>. check.sh runs it.
import com.jadesdomain.dns.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public class DnsOracle {
    public static void main(String[] args) throws Exception {
        List<String> lines = Files.readAllLines(Path.of(args[0]));
        PrintWriter rewritten = args.length > 2 ? new PrintWriter(Files.newBufferedWriter(Path.of(args[2]))) : null;
        for (String line : lines) {
            String[] parts = line.split(" ");
            String label = String.join(" ", Arrays.copyOf(parts, parts.length - 1));
            byte[] data = HexFormat.of().parseHex(parts[parts.length - 1]);
            DnsMessage m = DnsMessage.Companion.parse(data);
            System.out.println("== " + label + " rcode " + m.getHeader().getRcode().getCode() + " aa " + m.getHeader().getAuthoritative()
                               + " tc " + m.getHeader().getTruncated() + " rd " + m.getHeader().getRecursionDesired() + " ra " + m.getHeader().getRecursionAvailable());
            for (DnsQuestion q : m.getQuestions()) System.out.println("question " + q.getName().getDotted() + " " + q.getType().getCode());
            section("answer", m.getAnswers());
            section("authority", m.getAuthorities());
            section("additional", m.getAdditionals());
            if (rewritten != null) rewritten.println(label + " " + HexFormat.of().formatHex(m.toBytes()));
        }
        if (rewritten != null) rewritten.close();
    }

    // An IPv6 address as RFC 5952 writes it: the longest run of two or more zero groups as ::.
    static String shortV6(String text) {
        String[] g = text.split(":");
        if (g.length != 8) return text;
        int best = -1, bestLength = 1;
        for (int i = 0; i < 8; ) {
            int j = i;
            while (j < 8 && Integer.parseInt(g[j], 16) == 0) j++;
            if (j - i > bestLength) { best = i; bestLength = j - i; }
            i = j == i ? i + 1 : j;
        }
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < 8; i++) {
            if (i == best) { out.append(i == 0 ? "::" : ":"); i += bestLength - 1; continue; }
            out.append(Integer.toHexString(Integer.parseInt(g[i], 16)));
            if (i < 7) out.append(":");
        }
        return out.toString();
    }

    static void section(String name, List<ResourceRecord> records) {
        for (ResourceRecord r : records) {
            if (r.getType() == RecordType.OPT) continue;
            RData d = r.getRdata();
            int code = d instanceof RData.Unknown u ? u.getRawType() : r.getType().getCode();
            String text;
            if (d instanceof RData.A || d instanceof RData.AAAA || d instanceof RData.Ns || d instanceof RData.Cname || d instanceof RData.Ptr
                || d instanceof RData.Mx || d instanceof RData.Soa || d instanceof RData.Txt || d instanceof RData.Srv || d instanceof RData.Caa
                || d instanceof RData.Tlsa) {
                text = d instanceof RData.AAAA ? shortV6(d.presentation()) : d.presentation();
            } else {
                MessageWriter w = new MessageWriter();
                d.write(w);
                byte[] raw = w.toByteArray();
                text = "\\# " + raw.length + (raw.length == 0 ? "" : " " + HexFormat.of().formatHex(raw));
            }
            System.out.println(name + " " + r.getName().getDotted() + " " + r.getTtl() + " " + r.getKlass() + " " + code + " " + text);
        }
    }
}
