package b1format;

import java.util.Calendar;
import java.util.TimeZone;

/** Inhalt einer Datei im Datenaustausch-Speicherformat. */
public final class B1Datei {
    public final String freitext;
    public final String ersteller;
    /** Jahr, Monat, Tag, Stunde, Minute, Sekunde in UTC. */
    public final int[] zeitstempelUtc;
    public final B1Tabelle[] tabellen;
    /** Hinweise beim Einlesen von Excel, sonst leer. */
    public final String[] warnungen;

    /** Für den Export aus der App; der Zeitstempel ist der aktuelle Zeitpunkt. */
    public B1Datei(String freitext, String ersteller, B1Tabelle[] tabellen) {
        this.freitext = freitext;
        this.ersteller = ersteller;
        this.tabellen = tabellen;
        this.warnungen = new String[0];
        Calendar c = Calendar.getInstance(TimeZone.getTimeZone("UTC"));
        this.zeitstempelUtc = new int[] {
            c.get(Calendar.YEAR), c.get(Calendar.MONTH) + 1, c.get(Calendar.DAY_OF_MONTH),
            c.get(Calendar.HOUR_OF_DAY), c.get(Calendar.MINUTE), c.get(Calendar.SECOND)
        };
    }

    /** Übernimmt das Ergebnis der nativen Bibliothek. */
    B1Datei(Object[] d) {
        freitext = (String) d[0];
        ersteller = (String) d[1];
        zeitstempelUtc = (int[]) d[2];
        String[] namen = (String[]) d[3];
        String[][] felder = (String[][]) d[4];
        String[][][] saetze = (String[][][]) d[5];
        warnungen = (String[]) d[6];
        tabellen = new B1Tabelle[namen.length];
        for (int i = 0; i < namen.length; i++) {
            tabellen[i] = new B1Tabelle(namen[i], felder[i], saetze[i]);
        }
    }
}
