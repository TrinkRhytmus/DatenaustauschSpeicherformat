import b1format.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.Arrays;

/** Prüft die Brücke für die App auf dem PC. Aufruf: java JniTest <Ordner mit Testdaten> */
public class JniTest {
    static void pruefe(boolean ok, String name) {
        if (!ok) throw new AssertionError(name);
    }

    static String fehler(byte[] txt) {
        try {
            B1Format.txtLesen(txt);
            return "";
        } catch (B1Ausnahme e) {
            return e.regel;
        }
    }

    public static void main(String[] a) throws Exception {
        // Excel -> TXT -> Daten
        byte[] xlsx = Files.readAllBytes(Paths.get(a[0], "beispiel.xlsx"));
        B1Datei e = B1Format.excelLesen(xlsx, "Grüße", "App \uD83D\uDE00");
        pruefe(e.tabellen.length == 3 && e.warnungen.length == 3, "Excel lesen");
        byte[] txt = B1Format.txtSchreiben(e);
        B1Datei r = B1Format.txtLesen(txt);
        pruefe(r.freitext.equals("Grüße") && r.ersteller.equals("App \uD83D\uDE00"), "Header");
        pruefe(Arrays.equals(r.zeitstempelUtc, e.zeitstempelUtc), "Zeitstempel");
        for (int i = 0; i < 3; i++) {
            pruefe(r.tabellen[i].name.equals(e.tabellen[i].name), "Name");
            pruefe(Arrays.equals(r.tabellen[i].felder, e.tabellen[i].felder), "Felder");
            pruefe(Arrays.deepEquals(r.tabellen[i].saetze, e.tabellen[i].saetze), "Sätze");
        }
        pruefe(r.tabellen[0].saetze[2][0].equals("שלום Привет"), "Hebräisch und Russisch");

        // Export aus der App mit vielen Sätzen (prüft die Freigabe der JNI-Referenzen)
        String[][] saetze = new String[100000][];
        for (int i = 0; i < saetze.length; i++) saetze[i] = new String[] {"Tee|" + i, ""};
        B1Datei gross = new B1Datei("", "App", new B1Tabelle[] {
            new B1Tabelle("Groß", new String[] {"a", "b"}, saetze)});
        byte[] g = B1Format.txtSchreiben(gross);
        pruefe(Arrays.deepEquals(B1Format.txtLesen(g).tabellen[0].saetze, saetze), "viele Sätze");

        // Fehler kommen als B1Ausnahme an
        txt[200] ^= 1;
        pruefe(fehler(txt).equals("GR-18"), "Prüfsumme");
        pruefe(fehler("abc".getBytes(StandardCharsets.UTF_8)).equals("GR-01"), "fremde Datei");
        pruefe(fehler(null).equals("DATEN"), "null");
        saetze[5][1] = null;
        try {
            B1Format.txtSchreiben(gross);
            pruefe(false, "null-Wert");
        } catch (B1Ausnahme x) {
            pruefe(x.regel.equals("DATEN"), "null-Wert");
        }
        System.out.println("JNI-Test bestanden");
    }
}
