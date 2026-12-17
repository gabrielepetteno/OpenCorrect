"""Check the tray's offline writing dialog contract without opening a desktop."""
from pathlib import Path
import os
import unittest

TRAY = Path(__file__).resolve().parents[1] / "src/tray"


def source(name):
    path = TRAY / name
    return path.read_text(encoding="utf-8") if path.exists() else ""


def dialog_resource(binary, dialog_id):
    """Read the RT_DIALOG bytes as data. No executable code or window is loaded."""
    import ctypes as ct
    from ctypes import wintypes as wt

    kernel = ct.WinDLL("kernel32", use_last_error=True)
    for name, result, args in (
        ("LoadLibraryExW", wt.HMODULE, (wt.LPCWSTR, wt.HANDLE, wt.DWORD)),
        ("FindResourceW", wt.HRSRC, (wt.HMODULE, ct.c_void_p, ct.c_void_p)),
        ("SizeofResource", wt.DWORD, (wt.HMODULE, wt.HRSRC)),
        ("LoadResource", wt.HGLOBAL, (wt.HMODULE, wt.HRSRC)),
        ("LockResource", ct.c_void_p, (wt.HGLOBAL,)),
        ("FreeLibrary", wt.BOOL, (wt.HMODULE,)),
    ):
        fn = getattr(kernel, name)
        fn.argtypes = args
        fn.restype = result
    module = kernel.LoadLibraryExW(str(Path(binary).resolve(strict=True)), None, 2)
    if not module:
        raise ct.WinError(ct.get_last_error())
    try:
        entry = kernel.FindResourceW(module, dialog_id, 5)
        if not entry:
            raise AssertionError(f"Dialog {dialog_id} missing from {binary}")
        size = kernel.SizeofResource(module, entry)
        data = kernel.LockResource(kernel.LoadResource(module, entry))
        if not size or not data:
            raise ct.WinError(ct.get_last_error())
        return ct.string_at(data, size)
    finally:
        kernel.FreeLibrary(module)


class WritingDialog(unittest.TestCase):
    @unittest.skipUnless(os.environ.get("OC_TRAY_BINARY"), "Set OC_TRAY_BINARY to check the built tray")
    def test_compiled_dialogs(self):
        for resource_id, labels in (
            (4200, ["Scrittura italiana", "Regole personali", "Statistiche locali", "&Salva"]),
            (4210, ["Revisione del testo", "&Analizza", "&Risultati", "Chiudi"]),
        ):
            with self.subTest(resource=resource_id):
                blob = dialog_resource(os.environ["OC_TRAY_BINARY"], resource_id)
                self.assertEqual(blob[:4], b"\x01\x00\xff\xff")  # extended dialog
                for label in labels:
                    self.assertIn(label.encode("utf-16-le"), blob)

    def test_tray_entry_and_keyboard(self):
        main = source("main.cpp")
        self.assertIn("kMenuIdWriting", source("tray_commands.h"))
        self.assertRegex(main, r"AppendMenuW\(menu, MF_STRING, kMenuIdWriting,")
        self.assertRegex(main, r"case kMenuIdWriting:\s*WritingWindow::Show\(")
        self.assertIn("WritingWindow::HandleDialogMessage", main)
        cmake = source("CMakeLists.txt")
        for file in ("writing_window.cpp", "writing_window.rc"):
            self.assertIn(file, cmake)

    def test_accessible_native_controls(self):
        resource = source("writing_window.rc")
        for part in ("DIALOGEX", "DS_SETFONT", "ES_WANTRETURN", "ES_MULTILINE",
                     "BS_AUTOCHECKBOX", "IDCANCEL", "DEFPUSHBUTTON", "WS_TABSTOP"):
            self.assertIn(part, resource)
        self.assertRegex(resource, r"LTEXT [^\n]+[\r\n]+\s*EDITTEXT IDC_RULES,")

    def test_explicit_review_without_storage(self):
        main = source("main.cpp")
        self.assertRegex(main, r"case kMenuIdReview:\s*WritingWindow::ShowReview\(")
        code = source("writing_window.cpp")
        self.assertIn("INT_PTR CALLBACK ReviewDialog", code)
        review = code.split("INT_PTR CALLBACK ReviewDialog", 1)[1].split("\n    }\n", 1)[0]
        self.assertRegex(review, r"(?s)case IDOK:.*?Writing::Review\(")
        self.assertRegex(review, r"IDC_DRAFT,\s*EM_SETLIMITTEXT,\s*16000")
        self.assertNotRegex(review, r"WritingSettings|RegSetValue|[fF]ile|Clipboard|ShellExecute")
        self.assertIn("DestroyWindow(dialog)", review)
        resource = source("writing_window.rc")
        self.assertRegex(resource, r"EDITTEXT IDC_REPORT,.*ES_READONLY")

    def test_opt_in_and_explicit_save(self):
        code = source("writing_window.cpp")
        for api in ("Load", "Enabled", "Accepted", "Undone", "Reset", "Save"):
            self.assertIn(f"WritingSettings::{api}(", code)
        self.assertIn("Writing::Help()", code)
        self.assertRegex(code, r"IDC_RULES,\s*EM_SETLIMITTEXT,\s*4096")
        self.assertRegex(code, r"(?s)case IDOK:.*?WritingSettings::Save\(")
        self.assertEqual(code.count("WritingSettings::Save("), 1)
        self.assertNotRegex(code, r"OpenClipboard|ShellExecute|WinHttp|CreateProcess|https?://")


if __name__ == "__main__":
    unittest.main()
