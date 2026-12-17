using System;
using System.Runtime.InteropServices;
using System.Text;
static class Engine
{
    [DllImport("GlassEngine.dll", CharSet = CharSet.Unicode, ExactSpelling = true)]
    static extern int QueryPreview(string dir, string input, string lang, int mobile, int next,
        StringBuilder output, int capacity);

    public static string[] Suggest(string input, string lang = "it_IT", bool mobile = true, bool next = true)
    {
        var b = new StringBuilder(2048);
        if (QueryPreview(AppContext.BaseDirectory + @"dictionaries\", input, lang,
            mobile ? 1 : 0, next ? 1 : 0, b, b.Capacity) != 1)
            throw new Exception("Dizionario non disponibile");
        var fields = b.ToString().Split('|');
        return fields.Length == 5 ? fields : new[] { "", "", "", "0", "0" };
    }
    public static void Check()
    {
        if (Environment.GetEnvironmentVariable("OC_REQUIRE_CONTEXT") == "1" &&
            Suggest("Abbiamo ")[1] != "bisogno") throw new Exception("Modello di contesto mancante");
        if (Suggest("Oggi è una splendida giorn")[1] != "giornata" ||
            Suggest("Resto a ")[1] != "disposizione") throw new Exception("Contesto italiano");
        if (Suggest("voglio anch")[1] != "anche" || Suggest("buona ")[1] != "giornata" || Suggest("una casa")[3] == "1") throw new Exception("Suggerimenti errati");
    }
}
