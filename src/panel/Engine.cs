using System;
using System.Runtime.InteropServices;
using System.Text;
static class Engine
{
    [DllImport("GlassEngine.dll", CharSet = CharSet.Unicode, ExactSpelling = true)] static extern int Query(string dir, string input, string lang, StringBuilder output);
    public static string[] Suggest(string input, string lang = "it_IT")
    {
        var b = new StringBuilder(2048);
        if (Query(AppContext.BaseDirectory + @"dictionaries\", input, lang, b) != 1) throw new Exception("Dizionario non disponibile");
        return b.ToString().Split('|');
    }
    public static void Check()
    {
        if (Suggest("voglio anch")[1] != "anche" || Suggest("buona ")[1] != "giornata" || Suggest("una casa")[3] == "1") throw new Exception("Suggerimenti errati");
    }
}
