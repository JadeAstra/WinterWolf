// The parses of tools/dates/check.sh, as java.time reads them; parses.ww reads the same in ww.
import java.time.*;
import java.time.format.*;
import java.util.Locale;

public class ParseOracle {
  static String[] patterns = {null, "yyyyMMdd", "yyyy-MM-dd", "d MMM yyyy", "dd.MM.yyyy", "d.M.yyyy", "yyyyMMdd-HHmmss-SSS",
    "yyyy-MM-dd HH:mm", "yyyy-MM-dd HH:mm:ss", "EEE, d MMM yyyy HH:mm:ss", "EEEE d MMMM yyyy", "hh:mm a", "h:mm a", "HH:mm",
    "HH:mm:ss.SSS", "yy-MM-dd", "yyyy-DDD", "'Day' D 'of' yyyy", "MMM d, yyyy h:mm a", "HH", "yyyy-MM-dd'T'HH:mm:ss.SSSSSS"};
  static String[] texts = {"2026-11-06", "20261106", "6 Nov 2026", "06.11.2026", "6.11.2026", "20261106-143005-250",
    "2026-11-06 14:30", "2026-11-06 14:30:05", "Fri, 6 Nov 2026 14:30:05", "Friday 6 November 2026", "02:15 PM", "2:15 PM",
    "12:00 AM", "12:00 PM", "14:30", "14:30:05.123", "26-11-06", "2026-310", "Day 310 of 2026", "Nov 6, 2026 2:15 PM", "14",
    "2026-11-06T14:30:05.123456", "2026-11-06T14:30", "2026-11-06T14:30:05", "2026-11-06T14:30:05.5", "2026-11-06t14:30",
    "2026-02-30", "2026-13-01", "2026-1-01", "+2026-01-01", "+12026-01-01", "-0001-01-01", "2026-11-06x", "14:30:5",
    "Thu, 6 Nov 2026 14:30:05", "13:00 PM", "00:15 AM", "24:00", "14:60", "2026-366", "2024-366", "Day 0 of 2026",
    "2026-11-06T24:00", "14:30:05.1234567891", "nov 6, 2026 2:15 PM", "6 NOV 2026", "2026-11-06 14", "1:5 PM", "29.2.2023",
    "29.2.2024", "20260229", "20240229", "2026-11-06T14:30:05.", "14:30:", ""};
  public static void main(String[] a) {
    for (String p : patterns) {
      DateTimeFormatter f = p == null ? null : DateTimeFormatter.ofPattern(p, Locale.ENGLISH);
      for (String t : texts) {
        String d, tm, dt;
        try { d = (f == null ? LocalDate.parse(t) : LocalDate.parse(t, f)).toString(); } catch (Exception e) { d = "-"; }
        try { tm = (f == null ? LocalTime.parse(t) : LocalTime.parse(t, f)).toString(); } catch (Exception e) { tm = "-"; }
        try { dt = (f == null ? LocalDateTime.parse(t) : LocalDateTime.parse(t, f)).toString(); } catch (Exception e) { dt = "-"; }
        System.out.println(p + " | " + t + " | " + d + " | " + tm + " | " + dt);
      }
    }
  }
}
