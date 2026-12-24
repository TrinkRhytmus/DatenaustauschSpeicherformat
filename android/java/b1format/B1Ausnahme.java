package b1format;

/** Fehler beim Lesen oder Schreiben. {@link #regel} nennt die Regel der Spezifikation, z. B. GR-18. */
public final class B1Ausnahme extends Exception {
    public final String regel;

    public B1Ausnahme(String regel, String text) {
        super(text);
        this.regel = regel;
    }
}
