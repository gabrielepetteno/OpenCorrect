"""Check the bundle contract on any host, before compiling with Apple's SDK."""
from pathlib import Path
import plistlib

root = Path(__file__).resolve().parents[1]
folder = root / 'macos'
info = plistlib.loads((folder / 'Info.plist').read_bytes())
assert info['InputMethodServerControllerClass'] == 'OCController'
assert info['InputMethodConnectionName'] == info['CFBundleIdentifier'] + '_Connection'
assert info['LSUIElement'] and info['tsInputMethodCharacterRepertoireKey'] == ['Latn']
assert info['CFBundleExecutable'] == 'OpenCorrect'
source = (folder / 'OpenCorrect.mm').read_text(encoding='utf-8')
for guard in ('IsSecureEventInputEnabled', 'hasMarkedText', 'selectedRange', 'matches(', 'deactivateServer:'):
    assert guard in source, guard
for global_access in ('CGEventTapCreate', 'AXUIElement', 'NSPasteboard', 'addGlobalMonitor'):
    assert global_access not in source
print('PASS: input source metadata and integration guards')
