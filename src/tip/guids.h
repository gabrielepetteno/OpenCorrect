// Stable identifiers for the PredictiveInput text service.
// Generated once; must never change after first public registration,
// or existing installs will orphan their registry entries.
#pragma once

#include <initguid.h>

// CLSID of the text service COM object. Registered under the speech
// category, not as a keyboard - see registration.cpp.
// {F61965CB-3F6B-492B-85B0-EE0BE554E452}
DEFINE_GUID(CLSID_PredictiveInputTextService,
    0xf61965cb, 0x3f6b, 0x492b, 0x85, 0xb0, 0xee, 0x0b, 0xe5, 0x54, 0xe4, 0x52);

// TSF language profile GUID (LANGID 0xFFFF - every language).
// {04A9641D-1A0C-418C-864D-195586951A66}
DEFINE_GUID(GUID_PredictiveInputProfile,
    0x04a9641d, 0x1a0c, 0x418c, 0x86, 0x4d, 0x19, 0x55, 0x86, 0x95, 0x1a, 0x66);

// Reserved for future use (display attribute for inline autocorrect marking).
// {C3C12AE2-CE2D-43BD-B2FC-2F5FE797D1C8}
DEFINE_GUID(GUID_PredictiveInputDisplayAttribute,
    0xc3c12ae2, 0xce2d, 0x43bd, 0xb2, 0xfc, 0x2f, 0x5f, 0xe7, 0x97, 0xd1, 0xc8);

// The identifiers this text service used while it was still a keyboard
// TIP that had to be picked via Win+Space. Only used to
// remove that old registration when registering the current one (see
// RemoveLegacyKeyboardRegistration in registration.cpp), so a machine that
// had the old build installed doesn't keep a dead "Autocorrect (all
// languages)" entry in its keyboard list.
// {1D429F9E-276A-4A4B-9D63-0C3373360560}
DEFINE_GUID(CLSID_LegacyKeyboardTextService,
    0x1d429f9e, 0x276a, 0x4a4b, 0x9d, 0x63, 0x0c, 0x33, 0x73, 0x36, 0x05, 0x60);

// {F422C6B9-2104-49C9-9725-ACE34A274FB9}
DEFINE_GUID(GUID_LegacyKeyboardProfile,
    0xf422c6b9, 0x2104, 0x49c9, 0x97, 0x25, 0xac, 0xe3, 0x4a, 0x27, 0x4f, 0xb9);
