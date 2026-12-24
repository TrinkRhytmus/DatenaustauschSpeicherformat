package b1format;

/** Eine Tabelle mit Feldnamen und Sätzen. Alle Werte sind Text, leere Werte sind "". */
public final class B1Tabelle {
    public final String name;
    public final String[] felder;
    public final String[][] saetze;

    public B1Tabelle(String name, String[] felder, String[][] saetze) {
        this.name = name;
        this.felder = felder;
        this.saetze = saetze;
    }
}
