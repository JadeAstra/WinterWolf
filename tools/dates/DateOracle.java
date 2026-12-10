// The moves of tools/dates/check.sh, as java.time makes them; dates.ww makes the same in ww.
import java.time.*;
import java.time.format.*;
import java.time.temporal.*;
import java.util.function.Supplier;

public class DateOracle {
  static long x = 42;
  static long rnd(long n) { x = (x * 1103515245L + 12345L) % 2147483648L; return x % n; }
  static void out(Supplier<Object> f) {
    try { System.out.println(f.get()); } catch (Exception e) { System.out.println("error"); }
  }
  static String t(LocalTime t) { return t.toString(); }
  public static void main(String[] a) {
    long[] amounts = {0, 1, -1, 7, -7, 13, -13, 30, -30, 365, 1000, -1000, 12345, 100000000L, -100000000L, 999999999L, 3000000000L,
      100000000000L, -100000000000L, 400000000000L, Long.MAX_VALUE, Long.MIN_VALUE};
    long[] years = {2026, 2024, 2000, 1900, 1, 0, -1, -400, 9999, 10000, 999999999L, -999999999L};
    for (int k = 0; k < 400; k++) {
      long y = k < 12 ? years[k] : 1 + rnd(3000);
      int m = (int) (1 + rnd(12));
      int len = YearMonth.of((int) y, m).lengthOfMonth();
      int d = rnd(4) == 0 ? len : (int) (1 + rnd(len));
      LocalDate date = LocalDate.of((int) y, m, d);
      System.out.println("# " + date);
      long n = amounts[(int) rnd(amounts.length)];
      out(() -> date.plusDays(n)); out(() -> date.plusWeeks(n)); out(() -> date.plusMonths(n)); out(() -> date.plusYears(n));
      out(() -> date.minusDays(n)); out(() -> date.minusWeeks(n)); out(() -> date.minusMonths(n)); out(() -> date.minusYears(n));
      int small = (int) rnd(400) - 30;
      out(() -> date.withYear(small)); out(() -> date.withMonth(small % 14)); out(() -> date.withDayOfYear(small));
      out(() -> date.with(TemporalAdjusters.firstDayOfMonth())); out(() -> date.with(TemporalAdjusters.lastDayOfMonth()));
      out(() -> date.with(TemporalAdjusters.firstDayOfNextMonth())); out(() -> date.with(TemporalAdjusters.firstDayOfYear()));
      out(() -> date.with(TemporalAdjusters.lastDayOfYear())); out(() -> date.with(TemporalAdjusters.firstDayOfNextYear()));
      for (int w = 1; w <= 7; w++) {
        DayOfWeek dw = DayOfWeek.of(w);
        out(() -> date.with(TemporalAdjusters.next(dw))); out(() -> date.with(TemporalAdjusters.nextOrSame(dw)));
        out(() -> date.with(TemporalAdjusters.previous(dw))); out(() -> date.with(TemporalAdjusters.previousOrSame(dw)));
        out(() -> date.with(TemporalAdjusters.firstInMonth(dw))); out(() -> date.with(TemporalAdjusters.lastInMonth(dw)));
        int ord = (int) rnd(13) - 6;
        out(() -> date.with(TemporalAdjusters.dayOfWeekInMonth(ord, dw)));
      }
      LocalDate other = LocalDate.of((int) (1 + rnd(3000)), (int) (1 + rnd(12)), (int) (1 + rnd(28)));
      out(() -> ChronoUnit.DAYS.between(date, other)); out(() -> ChronoUnit.MONTHS.between(date, other)); out(() -> ChronoUnit.YEARS.between(date, other));
      LocalTime time = LocalTime.of((int) rnd(24), (int) rnd(60), (int) rnd(60), (int) (rnd(4) == 0 ? 0 : rnd(1000000000)));
      out(() -> t(time.plusHours(n))); out(() -> t(time.plusMinutes(n))); out(() -> t(time.plusSeconds(n))); out(() -> t(time.plusNanos(n)));
      out(() -> t(time.minusHours(n))); out(() -> t(time.minusMinutes(n))); out(() -> t(time.minusSeconds(n))); out(() -> t(time.minusNanos(n)));
      LocalDateTime dt = date.atTime(time);
      out(() -> dt.plusYears(n)); out(() -> dt.plusMonths(n)); out(() -> dt.plusWeeks(n)); out(() -> dt.plusDays(n));
      out(() -> dt.plusHours(n)); out(() -> dt.plusMinutes(n)); out(() -> dt.plusSeconds(n)); out(() -> dt.plusNanos(n));
      out(() -> dt.minusYears(n)); out(() -> dt.minusMonths(n)); out(() -> dt.minusWeeks(n)); out(() -> dt.minusDays(n));
      out(() -> dt.minusHours(n)); out(() -> dt.minusMinutes(n)); out(() -> dt.minusSeconds(n)); out(() -> dt.minusNanos(n));
    }
  }
}
