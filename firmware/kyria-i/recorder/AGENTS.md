# Windows diagnostics

Inherits ../AGENTS.md. Device.cs owns Windows HID discovery and I/O. Protocol.cs validates 33-byte Windows reports. Capture.cs owns the silent countdown and complete-window selection. Main.cs owns the CLI and file creation. compare.py only reads completed CSVs.

build.py derives the field names from ../metrics/metrics.h. Keep the numeric offsets in Protocol.cs aligned and run the accelerated tests/Simulate.cs through build.py --simulate. Do not open a real device during automated tests.

Profile.cs encodes volatile options. SplitForm.cs owns the split tests. ModeForm.cs owns the controller session and optional short trials. Confirm both halves for entry, require only the primary for the neutral typing exit. Restore typing in the trial cleanup path. Opening the form alone must leave the profile alone. compare.py combines histogram counts. paired.py matches controller flags 17 and 21 by workload, profile and USB orientation. Neither authorizes live changes.

Match Profile.DefaultMode to board/contract.h. The guided workflow starts and ends at mode 64. Mode 0 is recovery. TrialChecks.cs owns guided run acceptance, including activity on each hand. Focus applies only to the timed countdown. Preserve rejection markers and reasons.

Protocol.RequireGamingPair checks operation 5 on each half before controller profile writes. Keep the single-half typing escape independent. Profile.Parse accepts --gaming and the prior --melee alias. The ordinary recorder continues using 640-column windows. timing/ owns the foreground per-event capture.

The I tools require Installed.Signature from both halves for controller entry. --probe-i is read-only. Keep the typing escape available without the peer. Check timing/Fixture.cs and tests/Simulate.cs after protocol edits.

Installed.cs is generated. Profile.Controller copies a named controller policy and Profile.Apply checks both signatures before a controller write. Protocol passes the two-byte ID through the unused tail and repeats only pending writes. Check Selected after activation. ModeForm has two mode choices and a read-only status check. --trials opts into diagnostics.
