using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Effects;
using System.Windows.Media.Imaging;
using System.Windows.Media.Animation;
using System.Windows.Automation;
using System.Windows.Threading;
// Appearance and startup can control the installed fork. Other pages edit demo state only.
class Start : Window
{
    [STAThread]
    static void Main(string[] args)
    {
        var app = new Application(); app.Resources.MergedDictionaries.Add(new ResourceDictionary { Source = new Uri("pack://application:,,,/PresentationFramework.Fluent;component/Themes/Fluent.Light.xaml") });
        var win = new Start(); if (args.Contains("--general")) { win.page = 0; win.Draw(); }
        if (args.Contains("--check")) win.Loaded += (_, _) => win.Dispatcher.InvokeAsync(() => win.Check(), DispatcherPriority.ApplicationIdle);
        app.Run(win);
    }
    Canvas root = new(), panel, bar; TextBox editor;
    string[] pages = { "Generale", "Lingua", "Barra suggerimenti", "Tasti", "Scorciatoie", "App escluse", "Parole apprese" };
    string[] icons = { "\uE713", "\uE774", "\uE8BD", "\uE765", "\uE8AB", "\uE711", "\uE82D" };
    string[] themes = { "Chiaro", "Notte", "HireFast" };
    string[] langs = { "Italiano", "English", "Deutsch", "Español" }, codes = { "it_IT", "en_US", "de_DE", "es_ES" };
    string[] colors = { "Automatico", "Azzurro", "Verde", "Giallo", "Arancione", "Viola", "Accento Windows" };
    int design = 1; bool minimal => design == 1; bool brand => design == 2;
    int page = 2, theme = 3, tint = 0, alpha = 1, size = 1, lang = 0;
    bool strong = false, enabled = true, visible = true, mobile = true, after = true;
    bool dark => design == 3 || design == 0 && theme == 4 && Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "AppsUseLightTheme", 1) is 0;
    string ink => brand ? "#0E3A45" : dark ? "#F5F9FF" : "#12191F"; string sub => dark ? "#C0D1DB" : "#56636D"; string edge => dark ? "#445F7886" : "#30FFFFFF"; string rule => dark ? "#30FFFFFF" : "#190E384C";
    string[] current = new[] { "", "", "", "0" };
    string undo, changed; int undoPos;
    Dictionary<string, string> shortcuts = new() { { "grz", "grazie mille" }, { "aap", "a presto" } };
    List<string> exceptions = new(), words = new();
    static Color C(string v) => (Color)ColorConverter.ConvertFromString(v);
    static Brush B(string v) => new SolidColorBrush(C(v));
    static LinearGradientBrush Grad(params string[] values)
    {
        var g = new LinearGradientBrush() { StartPoint = new Point(.5, 0), EndPoint = new Point(.5, 1) };
        for (int i = 0; i < values.Length; i++) g.GradientStops.Add(new GradientStop(C(values[i]), i / (double)(values.Length - 1))); return g;
    }
    static DropShadowEffect Shadow(double blur = 16, double depth = 5, double opacity = .16, string color = "#233F50") => new() { BlurRadius = blur, ShadowDepth = depth, Direction = 270, Opacity = opacity, Color = C(color) };
    T Put<T>(Canvas parent, T item, double x, double y, double w, double h) where T : FrameworkElement
    {
        Canvas.SetTop(item, y); Canvas.SetLeft(item, x); item.Width = w; item.Height = h; parent.Children.Add(item); return item;
    }
    Border Box(Canvas p, double x, double y, double w, double h, double r, Brush bg, string line = "#00FFFFFF", double border = 1)
    {
        return Put(p, new Border { CornerRadius = new CornerRadius(r), Background = bg, BorderBrush = B(line), BorderThickness = new Thickness(border) }, x, y, w, h);
    }
    TextBlock Txt(Canvas p, string text, double x, double y, double width, double sz = 15, string color = null, bool bold = false, bool center = false)
    {
        return Put(p, new TextBlock { Text = text, Foreground = B(color ?? ink), FontSize = sz, FontWeight = bold ? FontWeights.SemiBold : FontWeights.Normal, TextAlignment = center ? TextAlignment.Center : TextAlignment.Left, TextTrimming = TextTrimming.CharacterEllipsis, IsHitTestVisible = false }, x, y, width, sz * 1.65);
    }
    void ActionAt(Canvas p, string label, double x, double y, double w, double h, Action act, double radius = 12)
    {
        var b = Put(p, new Button { Content = "", Background = Brushes.Transparent, BorderThickness = new Thickness(0), Cursor = Cursors.Hand }, x, y, w, h);
        var f = new FrameworkElementFactory(typeof(Border)); f.SetValue(Border.CornerRadiusProperty, new CornerRadius(radius)); f.SetBinding(Border.BackgroundProperty, new System.Windows.Data.Binding("Background") { RelativeSource = System.Windows.Data.RelativeSource.TemplatedParent });
        b.Template = new ControlTemplate(typeof(Button)) { VisualTree = f }; AutomationProperties.SetName(b, label);
        b.MouseEnter += (_, _) => b.Background = B("#247BD5FF"); b.MouseLeave += (_, _) => b.Background = Brushes.Transparent;
        b.Click += (_, _) => act();
    }
    void Line(int y) => Box(panel, 264, y, 648, 1, 0, B(rule));
    const string KeyPath = @"Software\CorrettoreItaliano";
    [System.Runtime.InteropServices.DllImport("user32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
    static extern IntPtr FindWindow(string cls, string title);
    [System.Runtime.InteropServices.DllImport("user32.dll")]
    static extern IntPtr SendMessageTimeout(IntPtr w, uint message, IntPtr wp, IntPtr lp, uint flags, uint timeout, out IntPtr result);
    [System.Runtime.InteropServices.DllImport("dwmapi.dll")]
    static extern int DwmSetWindowAttribute(IntPtr w, int attr, ref int value, int size);
    bool whitePreview => Environment.GetCommandLineArgs().Contains("--white-preview");
    void LoadStyle()
    {
        if (whitePreview) { theme = 0; design = 1; return; }
        using var k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(KeyPath);
        int Read(string name, int max, int fallback = 0) => k?.GetValue(name) is int v && v >= 0 && v <= max ? v : fallback;
        int s = Read("BarStyle", 26, 12);
        theme = s % 3; alpha = s / 3 % 3; size = s / 9; design = theme == 1 ? 3 : theme == 2 ? 2 : 1;
        tint = Read("HighlightColor", 6); strong = Read("HighlightStrong", 1) == 1;
    }
    // Packed style: theme + 3 * opacity + 9 * size. Keep in sync with CandidateWindow.
    void Apply()
    {
        if (whitePreview) return;
        try
        {
            using var k = Microsoft.Win32.Registry.CurrentUser.OpenSubKey(KeyPath, true);
            if (k == null) throw new Exception("Correttore non installato.");
            var w = FindWindow("CorrettoreItalianoTrayWindow", null);
            void Set(string key, int value, int cmd)
            {
                if (k.GetValue(key) is int v && v == value) return;
                if (w == IntPtr.Zero) k.SetValue(key, value);
                else if (SendMessageTimeout(w, 273, (IntPtr)cmd, IntPtr.Zero, 2, 1000, out _) == IntPtr.Zero || !Equals(k.GetValue(key), value))
                    throw new Exception("Il correttore non ha confermato il colore.");
            }
            k.SetValue("BarStyle", theme + 3 * alpha + 9 * size);
            Set("HighlightColor", tint, 1100 + tint);
            Set("HighlightStrong", strong ? 1 : 0, 1099);
        }
        catch (Exception e) { if (Environment.GetCommandLineArgs().Contains("--check")) throw; MessageBox.Show(e.Message); LoadStyle(); }
    }
    void Caption() { var h = new System.Windows.Interop.WindowInteropHelper(this).Handle; if (h != IntPtr.Zero) { int v = dark ? 1 : 0; DwmSetWindowAttribute(h, 20, ref v, 4); } }
    Start()
    {
        LoadStyle(); SourceInitialized += (_, _) => Caption();
        Activated += (_, _) => { if (whitePreview) return; var old = (theme, tint, size, alpha, strong); LoadStyle(); if (page == 0 || old != (theme, tint, size, alpha, strong)) Draw(); };
        Title = whitePreview ? "OpenCorrect 2.0 — Anteprima locale" : "OpenCorrect — Impostazioni barra"; WindowStyle = WindowStyle.SingleBorderWindow; ResizeMode = ResizeMode.CanResize; WindowStartupLocation = WindowStartupLocation.CenterScreen;
        FontFamily = new FontFamily("Segoe UI Variable Text, Segoe UI"); TextOptions.SetTextFormattingMode(this, TextFormattingMode.Ideal);
        root.Width = 944; root.Height = 658; Content = new Viewbox { Child = root, StretchDirection = StretchDirection.DownOnly };
        var work = SystemParameters.WorkArea; Width = Math.Min(970, work.Width); Height = Math.Min(710, work.Height); MinWidth = Math.Min(720, Width); MinHeight = Math.Min(510, Height);
        Draw(); Loaded += (_, _) => editor.Focus();
    }
    void Draw()
    {
        var old = editor?.Text ?? "Oggi è una splendida giorn"; int pos = editor?.CaretIndex ?? old.Length;
        root.Children.Clear(); Caption();
        var skins = Application.Current.Resources.MergedDictionaries;
        var uri = new Uri("pack://application:,,,/PresentationFramework.Fluent;component/Themes/Fluent." + (dark ? "Dark" : "Light") + ".xaml");
        if (skins[0].Source != uri) skins[0] = new ResourceDictionary { Source = uri };
        Background = B(dark ? "#202020" : "#F3F3F3");
        root.Background = Background;
        panel = Put(root, new Canvas(), 0, -35, 944, 692);
        Box(panel, 245, 48, 691, 630, 9, B(dark ? "#292929" : "#F9F9F9"), rule);
        for (int i = 0; i < 7; i++)
        {
            int j = i, y = 63 + i * 39; bool active = i == page; string fg = active ? (dark ? "#91E9FF" : "#105D82") : ink;
            if (active)
            {
                Box(panel, 17, y, 217, 37, 5, B(dark ? "#3D3D3D" : "#E6E6E6"));
                Box(panel, 17, y + 10, 3, 17, 2, B(dark ? "#60CDFF" : "#0067C0"));
            }
            Txt(panel, icons[i], 35, y + 9, 23, 17, fg).FontFamily = new FontFamily("Segoe Fluent Icons, Segoe MDL2 Assets");
            Txt(panel, pages[i], 64, y + 7, 166, 15, fg, active); ActionAt(panel, pages[i], 22, y, 208, 37, () => { page = j; Draw(); });
        }
        Txt(panel, whitePreview ? "Anteprima locale" : "Aspetto e avvio salvati.", 34, 601, 197, 13, sub);
        Txt(panel, whitePreview ? "Nessuna modifica di sistema" : "Altre opzioni in prova.", 34, 620, 197, 13, sub);
        Txt(panel, pages[page], 264, 59, 645, 23, ink, true);
        if (page == 2) Appearance(); else Other();
        Txt(panel, "Prova di scrittura", 264, 552, 640, 16, ink, true);
        bar = Put(root, new Canvas(), 360, 546, 456, 45);
        editor = Put(root, new TextBox { Text = old, FontSize = 15, Padding = new Thickness(10, 2, 10, 2), VerticalContentAlignment = VerticalAlignment.Center, MaxLength = 500 }, 264, 597, 648, 38);
        InputMethod.SetIsInputMethodEnabled(editor, false); editor.CaretIndex = pos;
        editor.TextChanged += (_, _) => Refresh(); editor.SelectionChanged += (_, _) => Refresh(); editor.PreviewKeyDown += HandleKey; Refresh();
    }

    string[] soft = { "#47CEE2", "#CFE1FF", "#CDECCF", "#FFF1A8", "#FFD9B8", "#E4D7FF", "#DAC5A6" };
    string[] deep = { "#097C92", "#0A64D8", "#1F8A3C", "#C99400", "#D9620B", "#6B3FD1", "#795534" };
    Brush Jewel(int i, bool intense)
    {
        string mid = intense ? deep[i] : soft[i];
        if (i == 0) return B(dark ? "#60CDFF" : brand ? "#15515F" : "#0067C0"); return B(mid);
    }
    void Appearance()
    {
        int a = (int)Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\DWM", "AccentColor", 0xD77800);
        int R = a & 255, G = a >> 8 & 255, L = a >> 16 & 255;
        deep[6] = $"#{R:X2}{G:X2}{L:X2}"; soft[6] = $"#{R + (255 - R) * 3 / 4:X2}{G + (255 - G) * 3 / 4:X2}{L + (255 - L) * 3 / 4:X2}";
        Txt(panel, "Colore del suggerimento centrale", 264, 108, 645, 16, ink, true);
        for (int i = 0; i < 7; i++)
        {
            int j = i, x = 264 + 95 * i;
            if (minimal)
            {
                Box(panel, x + 13, 138, 46, 46, 23, B(i == 0 ? "#0067C0" : soft[i]), "#15000000");
                if (tint == i) Box(panel, x + 9, 134, 54, 54, 27, Brushes.Transparent, "#30303A", 2);
                ActionAt(panel, colors[i], x, 138, 78, 46, () => { tint = j; Apply(); Draw(); }); continue;
            }
            if (tint == i) Box(panel, x - 4, 134, 86, 54, 16, Brushes.Transparent, dark ? "#98E9FF" : "#57B7DE", 2.4).Effect = Shadow(9, 1, .5, "#279ECC");
            Box(panel, x, 138, 78, 46, 13, i == 0 && brand ? Jewel(0, true) : i == 0 ? Grad("#CAF9FF", "#6BD9F1", "#47B5DB", "#81E7EF") : Jewel(i, strong), "#758FA8AF", 1.3);
            Box(panel, x + 2, 140, 74, 41, 11, Brushes.Transparent, "#88FFFFFF");
            ActionAt(panel, colors[i], x, 138, 78, 46, () => { tint = j; Apply(); Draw(); });
        }
        Txt(panel, tint == 0 ? "Automatico (colore del tema)" : colors[tint], 264, 196, 640, 14, sub);
        Line(225);
        Toggle("Colori intensi", tint == 0 ? "Per regolare il contrasto, scegli un colore diverso da Automatico." : "Usa una tonalità più profonda per il suggerimento centrale.", 239, strong, () => { strong = !strong; Apply(); }, tint != 0);
        Line(297);
        Txt(panel, "Impostazioni visive", 264, 310, 640, 16, ink, true);
        Choice("Tema", themes, theme, 264, 341, 208, i => { theme = i; design = i == 1 ? 3 : i == 2 ? 2 : 1; });
        Choice("Opacità", new[] { "85%", "93%", "100%" }, alpha, 485, 341, 200, i => alpha = i);
        Choice("Testo", new[] { "Piccolo", "Medio", "Grande" }, size, 698, 341, 214, i => size = i);
        Txt(panel, "Anteprima barra", 264, 427, 640, 16, ink, true);
        Box(panel, 264, 456, 648, 86, 14, dark ? B("#22343E46") : Grad("#216A8897", "#30FFFFFF"), rule);
        var demo = Put(panel, new Canvas(), 360, 476, 456, 46); Render(demo, new[] { "giorn", "giornata", "giorno", "1" }, false);
    }
    void Toggle(string name, string hint, int y, bool on, Action act, bool available = true)
    {
        Txt(panel, name, 264, y, 560, 16, ink, true); Txt(panel, hint, 264, y + 23, 565, 14, sub);
        Box(panel, 856, y + 8, 56, 28, 14, on ? B("#0067C0") : B("#50647A87"), "#20FFFFFF");
        Box(panel, on ? 886 : 858, y + 10, 24, 24, 12, B("#FFFFFF")).Effect = Shadow(5, 1, .22);
        if (available) ActionAt(panel, name, 851, y + 4, 65, 38, () => { act(); Draw(); });
    }
    void Choice(string label, string[] values, int index, int x, int y, int width, Action<int> pick)
    {
        Txt(panel, label, x, y, width, 15);
        var combo = Put(panel, new ComboBox { ItemsSource = values, SelectedIndex = index, FontSize = 14, VerticalContentAlignment = VerticalAlignment.Center }, x, y + 26, width, 36);
        AutomationProperties.SetName(combo, label);
        combo.SelectionChanged += (_, _) => { if (combo.SelectedIndex >= 0) { pick(combo.SelectedIndex); if (page == 2) Apply(); Draw(); } };
    }
    void Render(Canvas c, string[] vals, bool live)
    {
        c.Children.Clear(); c.Opacity = new[] { .85, .93, 1.0 }[alpha]; double w = c.Width;
        Box(c, 0, 0, w, 45, theme == 0 ? 19 : 9, dark ? B("#2C2C2C") : brand ? Grad("#F8F6F2", "#D9E7E5") : B("#FFFFFF"), dark ? "#474747" : "#DDDDDD");
        double cell = (w - 8) / 3;
        for (int i = 0; i < 3; i++)
        {
            int j = i; double x = 4 + cell * i; bool hot = i == 1 && vals[3] == "1";
            if (hot)
            {
                Box(c, x, 4, cell, 37, theme == 0 ? 15 : 6, Jewel(tint, strong));
            }
            else if (i < 2 && vals[3] != "1") Box(c, x + cell, 15, 1, 15, 0, B(rule));
            var label = Txt(c, vals[i], x + 4, 13 - size, cell - 8, 12 + size * 2, hot ? (tint == 0 && dark ? "#001E2C" : strong || tint == 0 ? "#FFFFFF" : "#172632") : (dark ? "#F2F9FF" : "#455361"), i == 1, true);
            if (live && vals[i].Length > 0) ActionAt(c, vals[i], x, 3, cell, 39, () => Accept(j));
        }
    }
    // The example field calls the prediction library directly, without hooking the keyboard.
    void Refresh()
    {
        var text = editor.Text[..editor.CaretIndex]; current = new[] { "", "", "", "0" };
        if (enabled && editor.SelectionLength == 0 && text.Length > 0)
        {
            current = Engine.Suggest(text, codes[lang], visible && mobile, visible && after);
            if (current[3] != "2")
            {
                var word = current[0];
                if (shortcuts.TryGetValue(word, out var expansion)) current = new[] { word, expansion, "", "1", "3" };
                if (words.Contains(word, StringComparer.OrdinalIgnoreCase)) current = new[] { word, "", "", "0" };
            }
        }
        if (visible && current.Take(3).Any(v => v.Length > 0)) Render(bar, current, true);
        else { bar.Children.Clear(); Txt(bar, "Scrivi qui sotto per provare i suggerimenti", 5, 12, 470, 14, sub, false, true); }
    }
    void Accept(int i, string end = " ")
    {
        var val = current[i]; int pos = editor.CaretIndex;
        if (val.Length == 0) return;
        var prefix = current[3] == "2" ? "" : current[0]; var text = editor.Text;
        if (!text[..pos].EndsWith(prefix, StringComparison.Ordinal)) return;
        undo = text; undoPos = pos; changed = text.Remove(pos - prefix.Length, prefix.Length).Insert(pos - prefix.Length, val + end);
        editor.Text = changed; editor.CaretIndex = pos - prefix.Length + val.Length + end.Length; editor.Focus();
    }
    void HandleKey(object sender, KeyEventArgs e) => ProcessKey(e, Keyboard.Modifiers);
    void ProcessKey(KeyEventArgs e, ModifierKeys modifiers)
    {
        bool afterAcceptance = changed != null && undo != null && changed == editor.Text &&
            editor.CaretIndex == undoPos + changed.Length - undo.Length;
        if (e.Key != Key.Escape) changed = null;
        if (!enabled || editor.SelectionLength > 0 || modifiers != ModifierKeys.None) return;
        if (e.Key == Key.Escape)
        {
            if (afterAcceptance && undo != null) { editor.Text = undo; editor.CaretIndex = undoPos; }
            else { bar.Children.Clear(); current = new[] { "", "", "", "0" }; }
            changed = null; e.Handled = true; return;
        }
        if (e.Key == Key.Space && current[3] == "1") { Accept(1); e.Handled = true; return; }
        if (e.Key == Key.Tab && visible && current[1].Length > 0) { Accept(1); e.Handled = true; return; }
        if (e.Key == Key.OemPeriod || e.Key == Key.OemComma)
        {
            var mark = e.Key == Key.OemPeriod ? "." : ",";
            int mask = mark == "." ? 1 : 2;
            if (current[3] == "1" && (int.Parse(current[4]) & mask) != 0)
            {
                Accept(1, mark); e.Handled = true; return;
            }
            int pos = editor.CaretIndex;
            if (afterAcceptance && pos > 0 && editor.Text[pos - 1] == ' ')
            {
                editor.Text = editor.Text.Remove(pos - 1, 1).Insert(pos - 1, mark); editor.CaretIndex = pos; e.Handled = true;
            }
        }
        changed = null;
    }

    const string RunPath = @"Software\Microsoft\Windows\CurrentVersion\Run", RunName = "CorrettoreItalianoTray";
    static string TrayPath => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "CorrettoreItaliano", "PredictiveInputTray.exe");
    static string RunValue() => Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\" + RunPath, RunName, null) as string;
    static bool AutoStart() => string.Equals(RunValue()?.Trim('"'), TrayPath, StringComparison.OrdinalIgnoreCase);
    // Delegate to the tray when available so both settings windows share a single Run value.
    void ChangeStartup()
    {
        if (whitePreview) return;
        try
        {
            bool enable = !AutoStart();
            if (enable && !File.Exists(TrayPath)) throw new Exception("Correttore non trovato.");
            if (enable && RunValue() != null) throw new Exception("La voce di avvio indica un percorso diverso. Verifica le impostazioni di Windows.");
            var w = FindWindow("CorrettoreItalianoTrayWindow", null);
            if (w != IntPtr.Zero)
            {
                if (SendMessageTimeout(w, 273, (IntPtr)1003, IntPtr.Zero, 2, 1500, out _) == IntPtr.Zero) throw new Exception("Il correttore non risponde.");
            }
            else
            {
                using var k = Microsoft.Win32.Registry.CurrentUser.CreateSubKey(RunPath);
                if (enable) k.SetValue(RunName, "\"" + TrayPath + "\""); else k.DeleteValue(RunName, false);
            }
            if (AutoStart() != enable) throw new Exception("Windows non ha confermato la modifica.");
        }
        catch (Exception e) { if (Environment.GetCommandLineArgs().Contains("--check")) throw; MessageBox.Show(e.Message); }
    }
    void Other()
    {
        if (page == 0)
        {
            Toggle("Avvia con Windows", "Avvia il correttore in background quando accedi a Windows.", 108, AutoStart(), ChangeStartup, !whitePreview);
            Txt(panel, "Prova di scrittura", 264, 182, 640, 16, ink, true);
            Toggle("Correttore attivo", "Applica le correzioni nel campo di prova.", 219, enabled, () => enabled = !enabled);
            Toggle("Mostra la barra", "Visualizza fino a tre proposte mentre scrivi.", 294, visible, () => visible = !visible);
            Toggle("Completa con Spazio", "Accetta la parola centrale quando è evidenziata.", 369, mobile, () => mobile = !mobile);
            Toggle("Parola successiva", "Proponi parole dopo uno spazio in italiano.", 444, after, () => after = !after);
            Line(166); Line(277); Line(352); Line(427);
            Txt(panel, "Queste quattro opzioni valgono solo per il campo di prova.", 264, 507, 640, 14, sub); return;
        }
        if (page == 1) { Choice("Dizionario di prova", langs, lang, 264, 122, 310, i => lang = i); Txt(panel, "La previsione della parola successiva è disponibile in italiano.", 264, 220, 640, 15, sub); return; }
        if (page == 3)
        {
            var labels = new[] { "Accetta il suggerimento evidenziato", "Inserisci la proposta centrale", "Ignora o annulla l’ultima correzione", "Cancella un carattere", "Sostituisci lo spazio finale" };
            for (int i = 0; i < 5; i++) { int y = 118 + i * 72; Txt(panel, labels[i], 264, y + 5, 470, 16); Box(panel, 768, y, 144, 36, 11, B("#33B5C9D7"), edge); Txt(panel, new[] { "Spazio", "Tab", "Esc", "Backspace", ".   ," }[i], 768, y + 6, 144, 15, ink, true, true); Line(y + 53); }
            return;
        }
        bool shortcut = page == 4, apps = page == 5;
        Txt(panel, shortcut ? "Espandi un’abbreviazione con Spazio." : apps ? "Elenco dimostrativo. Le app aperte sul PC non saranno modificate." : "Conserva queste parole così come le scrivi nella prova.", 264, 110, 650, 15, sub);
        var list = apps ? exceptions : words;
        TextBox Field(int x, int w, string hint)
        {
            Box(panel, x, 174, w, 39, 12, B("#38A6BFCB"), edge);
            Txt(panel, hint, x, 148, w, 14);
            var t = Put(panel, new TextBox { Background = Brushes.Transparent, BorderThickness = new Thickness(0), Foreground = B(ink), FontSize = 15, MaxLength = 45 }, x + 10, 181, w - 20, 28);
            InputMethod.SetIsInputMethodEnabled(t, false); return t;
        }
        var field = Field(264, shortcut ? 155 : 500, shortcut ? "Abbreviazione" : apps ? "Nome applicazione" : "Parola");
        var expansion = shortcut ? Field(432, 332, "Testo completo") : null;
        Box(panel, 778, 174, 134, 39, 18, Jewel(0, true)); Txt(panel, "Aggiungi", 778, 182, 134, 15, "#FFFFFF", true, true);
        ActionAt(panel, "Aggiungi", 778, 174, 134, 39, () =>
        {
            var key = field.Text.Trim(); if (key.Length == 0) return;
            if (shortcut) { if (expansion.Text.Trim() == "" || shortcuts.Count >= 6) return; shortcuts[key] = expansion.Text.Trim(); }
            else if (!list.Contains(key) && list.Count < 6) list.Add(key);
            Draw();
        });
        var rows = shortcut ? shortcuts.Keys.ToList() : list;
        if (rows.Count == 0) Txt(panel, "Nessun elemento", 264, 258, 640, 15, sub);
        for (int i = 0; i < rows.Count; i++)
        {
            string key = rows[i]; int y = 238 + i * 46;
            Txt(panel, shortcut ? key + "    →    " + shortcuts[key] : key, 264, y, 518, 15);
            Txt(panel, "Rimuovi", 815, y, 97, 14, dark ? "#98E9FF" : "#106482", false, true);
            ActionAt(panel, "Rimuovi " + key, 815, y - 5, 97, 33, () => { if (shortcut) shortcuts.Remove(key); else list.Remove(key); Draw(); }); Line(y + 32);
        }
    }
    void Check()
    {
        try
        {
            if (Environment.GetCommandLineArgs().Contains("--live-test"))
            {
                var original = (theme, tint, size, alpha, strong);
                try
                {
                    (theme, tint, size, alpha, strong) = (1, 3, 2, 2, true); Apply(); LoadStyle();
                    if ((theme, tint, size, alpha, strong) != (1, 3, 2, 2, true)) throw new Exception("Scrittura non riuscita");
                }
                finally { (theme, tint, size, alpha, strong) = original; Apply(); LoadStyle(); }
                if (original != (theme, tint, size, alpha, strong)) throw new Exception("Ripristino non riuscito");
                File.WriteAllText("live-test.txt", "OK: Notte e ripristino tema iniziale, colore, intensità, dimensione, opacità e ripristino");
            }
            page = 0; Draw(); UpdateLayout();
            var startupButton = panel.Children.OfType<Button>().SingleOrDefault(b => AutomationProperties.GetName(b) == "Avvia con Windows");
            if ((startupButton == null) != whitePreview) throw new Exception("Interruttore avvio mancante");
            if (Environment.GetCommandLineArgs().Contains("--check-startup"))
            {
                foreach (bool wanted in new[] { true, false, true })
                {
                    if (AutoStart() != wanted) panel.Children.OfType<Button>().Single(b => AutomationProperties.GetName(b) == "Avvia con Windows").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                    if (AutoStart() != wanted || (!wanted && RunValue() != null)) throw new Exception("Verifica avvio fallita");
                }
                File.WriteAllText("avvio-test.txt", "OK: attivo, disattivo, attivo. " + RunValue());
            }
            Engine.Check(); if (WindowStyle == WindowStyle.None || !IsEnabled || ResizeMode != ResizeMode.CanResize) throw new Exception("Controlli finestra"); if (!whitePreview && theme + 3 * alpha + 9 * size != (int)Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\Software\CorrettoreItaliano", "BarStyle", 12)) throw new Exception("Stile iniziale errato");
            if (editor.Text.EndsWith("giorn") && current[1] != "giornata") throw new Exception("Concordanza di genere");
            for (int i = 0; i < 7; i++) { page = i; Draw(); UpdateLayout(); }
            page = 2; foreach (var n in new[] { 2, 1, 3 })
            {
                design = n; theme = new[] { 0, 0, 2, 1 }[n]; Draw(); UpdateLayout();
                var bmp = new RenderTargetBitmap(944, 658, 96, 96, PixelFormats.Pbgra32); bmp.Render(root);
                var enc = new PngBitmapEncoder(); enc.Frames.Add(BitmapFrame.Create(bmp)); using var fs = File.Create("tema" + n + ".png"); enc.Save(fs);
            }
            editor.Text = "Oggi è una splendida giorn"; editor.CaretIndex = editor.Text.Length;
            if (current[1] != "giornata") throw new Exception("Concordanza");
            editor.Text = "buona "; editor.CaretIndex = 6; Accept(1);
            if (editor.Text != "buona giornata ") throw new Exception("Parola successiva");
            editor.Text = "voglio anch"; editor.CaretIndex = editor.Text.Length; Accept(1);
            if (editor.Text != "voglio anche ") throw new Exception("Completamento");
            bool SendKey(Key key, ModifierKeys modifiers = ModifierKeys.None)
            {
                var e = new KeyEventArgs(Keyboard.PrimaryDevice, PresentationSource.FromVisual(editor), 0, key);
                e.RoutedEvent = Keyboard.PreviewKeyDownEvent;
                // Synthetic key events must not inherit physical modifiers from the desktop.
                ProcessKey(e, modifiers);
                return e.Handled;
            }
            if (!SendKey(Key.Escape) || editor.Text != "voglio anch") throw new Exception("Ripristino con Esc");
            if (SendKey(Key.Space, ModifierKeys.Control) || editor.Text != "voglio anch") throw new Exception("Ctrl+Spazio");
            if (!SendKey(Key.Space) || editor.Text != "voglio anche ") throw new Exception("Spazio");
            if (!SendKey(Key.OemPeriod) || editor.Text != "voglio anche.") throw new Exception("Punto dopo Spazio");
            editor.Text = "voglio anch"; editor.CaretIndex = editor.Text.Length;
            if (SendKey(Key.OemComma)) throw new Exception("Virgola su prefisso mobile");
            if (!SendKey(Key.Space) || SendKey(Key.Back) || editor.Text != "voglio anche ")
                throw new Exception("Backspace deve restare al campo di testo");
            editor.Select(0, 3);
            if (SendKey(Key.Space)) throw new Exception("Selezione");
            visible = false;
            editor.Text = "voglio anch"; editor.CaretIndex = editor.Text.Length;
            if (current[3] == "1") throw new Exception("Completamento attivo con barra nascosta");
            visible = true;
            mobile = false; Refresh();
            if (current[3] == "1") throw new Exception("Completamento disattivato");
            mobile = true; Refresh();
            if (current.Length < 5 || current[4] != "0") throw new Exception("Punteggiatura su prefisso mobile");
            editor.Text = "Io o fatto"; editor.CaretIndex = editor.Text.Length;
            if (current[1] != "Io ho fatto" || SendKey(Key.Space)) throw new Exception("Frase facoltativa");
            Accept(1);
            if (editor.Text != "Io ho fatto " || !SendKey(Key.Escape) || editor.Text != "Io o fatto")
                throw new Exception("Ripristino della frase");
            editor.Text = "Qual'è"; editor.CaretIndex = editor.Text.Length;
            if (!SendKey(Key.Space) || editor.Text != "Qual è " || !SendKey(Key.Escape) || editor.Text != "Qual'è")
                throw new Exception("Correzione estesa");
            editor.Text = "Come stai ?"; editor.CaretIndex = editor.Text.Length;
            if (current[1] != "stai?") throw new Exception("Spazio prima della punteggiatura");
            editor.Text = "scrivo perche"; editor.CaretIndex = editor.Text.Length;
            if (current[1] != "perché" || current[4] != "3") throw new Exception("Accento e punteggiatura");
            File.WriteAllText("esito.txt", "OK: 7 pagine, 3 temi, completamento, parola successiva, barra nascosta, accenti, punteggiatura, Esc, Spazio, Backspace, selezione e correzioni di frase");
        }
        catch (Exception e) { Environment.ExitCode = 1; File.WriteAllText("esito.txt", e.ToString()); }
        Close();
    }
}
