// remote_id.example.h - OPTIONAL: build your remote's ID into the firmware.
//
// Normally you don't need this: the bridge learns your remote's address and
// ID from one button press and keeps them. Use it if you already know them
// (from tools/remote_decoder, or /status on a paired bridge) and want the
// bridge to work right after flashing, with no pairing step.
//
// 1. Copy this file to remote_id.h in this same folder.
// 2. Replace the numbers below with your remote's.
// remote_id.h is listed in .gitignore, so your ID stays out of git.
//
// The bridge uses these only when it has no remote saved yet. A remote it
// has already learned (or one you pair later with /learn) takes priority.

const uint8_t PRESET_REMOTE_ADDR[5] = { 0xAA, 0x31, 0x01, 0x21, 0x20 };
const uint8_t PRESET_REMOTE_ID[4]   = { 0x01, 0x0A, 0x12, 0x31 };  // example only, not a real remote
