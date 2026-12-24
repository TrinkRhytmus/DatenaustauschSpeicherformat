package b1format;

/**
 * Zugang zum Datenaustausch-Speicherformat für die App (Kotlin oder Java).
 * Alle Aufrufe arbeiten auf Byte-Feldern und passen damit zu InputStream und
 * OutputStream aus der Dateiauswahl von Android. Bitte nicht im UI-Thread aufrufen.
 */
public final class B1Format {
    static {
        System.loadLibrary("b1format_jni");
    }

    private B1Format() {}

    /** Liest eine Excel-Datei (.xlsx). Hinweise stehen in {@link B1Datei#warnungen}. */
    public static B1Datei excelLesen(byte[] xlsx, String freitext, String ersteller)
            throws B1Ausnahme {
        return new B1Datei(nativExcelLesen(xlsx, freitext, ersteller, false));
    }

    /** Export-Schnittstelle: erzeugt den Inhalt der TXT-Datei. */
    public static byte[] txtSchreiben(B1Datei d) throws B1Ausnahme {
        int n = d.tabellen.length;
        String[] namen = new String[n];
        String[][] felder = new String[n][];
        String[][][] saetze = new String[n][][];
        for (int i = 0; i < n; i++) {
            namen[i] = d.tabellen[i].name;
            felder[i] = d.tabellen[i].felder;
            saetze[i] = d.tabellen[i].saetze;
        }
        return nativTxtSchreiben(d.freitext, d.ersteller, d.zeitstempelUtc, namen, felder, saetze);
    }

    /** Import-Schnittstelle: prüft den Inhalt einer TXT-Datei vollständig und liefert die Daten. */
    public static B1Datei txtLesen(byte[] txt) throws B1Ausnahme {
        return new B1Datei(nativTxtLesen(txt));
    }

    private static native Object[] nativExcelLesen(
            byte[] xlsx, String freitext, String ersteller, boolean versteckte) throws B1Ausnahme;

    private static native Object[] nativTxtLesen(byte[] txt) throws B1Ausnahme;

    private static native byte[] nativTxtSchreiben(
            String freitext, String ersteller, int[] zeit,
            String[] namen, String[][] felder, String[][][] saetze) throws B1Ausnahme;
}
