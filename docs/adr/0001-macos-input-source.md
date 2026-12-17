# Italian input on Apple silicon

## Context

The Windows TSF service cannot run on macOS. The Italian engine and the bounded preference counters have no dependency on an editor.

## Decision

Use an InputMethodKit controller per client and a shared read-only Italian engine. Use UTF-16 offsets across Cocoa and the C++ editing rules. Keep preference persistence in user defaults. Avoid global event monitors and clipboard edits. Reject stale selections before changing text.

## Consequences

The source must be selected by the user. Compatibility depends on client range support. AppKit integration and real-world typing require separate checks. Windows retains its registry storage, TSF service and existing installer.
