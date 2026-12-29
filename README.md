# GTA VI "Please wait..." fix

A small one-shot PS5 payload for Grand Theft Auto VI. There is one build for each title ID:

| Game | Files | Status |
|---|---|---|
| `PPSA01547`, version 01.003.001 | `PPSA01547-please-wait-fix.elf`, `PPSA01547-please-wait-fix-restore.elf` | Confirmed working by testing (20 December 2026) |
| `PPSA38500`, version 01.002.001 | `PPSA38500-please-wait-fix.elf`, `PPSA38500-please-wait-fix-restore.elf` | Same code, not tested on a console yet |

It is for one situation: the game is installed as a package, the backport files sit in
`/data/homebrew/backports/<TITLE_ID>` (ShadowMount Plus overlay), and the game stays on **"Please wait..."**
forever instead of starting.

The payload changes one number in the console's stored copy of the game's settings
(`attributePub` 4 -> 6) and keeps a backup. A second payload puts the backup back.

Use the files that match your game's title ID. The steps below use `PPSA01547`; for the other game, read
`PPSA38500` wherever it says `PPSA01547`.

Version 1.0 was a test build for `PPSA01547` that changed the wrong file; do not use it.

## Do you need it?

Use it only if all of these are true:

- the game is installed on the console as a package (PKG),
- the backport files are in `/data/homebrew/backports/PPSA01547`,
- the game never gets past "Please wait...",
- your firmware is 5.00 to 13.xx. **Do not use it on firmware 14.xx:** the console refuses the changed value there and
  the game never starts. Version 1.1 and older did not check this; to undo them, send the restore ELF and restart.

You do not need it if the game starts, or if you built your own package with the backport files inside it.

## How to use

1. Start from a fresh restart of the PS5. **Do not start the game first:** if it gets stuck on
   "Please wait..." before the fix is in, the console can crash.
2. Get your payload loader running as usual and send `PPSA01547-please-wait-fix.elf` with your payload sender.
3. Wait for the message `GTA VI Please Wait Fix 1.2: PPSA01547 fixed (attributePub 4 -> 6)`.
4. Restart the PS5 again.
5. Load your usual payloads (kstuff, ShadowMount Plus and so on) and start the game.

You only do this once. It stays after restarts. If you delete and reinstall the game, do it again.

| Message | Meaning |
|---|---|
| `fixed (attributePub 4 -> 6)` | Done. Restart the PS5. |
| `already fixed` | It was done before. Restart the PS5 if you have not yet. |
| `is not installed` | `PPSA01547` is not installed as a package on this console. Nothing changed. |
| `not needed on firmware 4.xx` | Nothing changed. |
| `not for firmware 14.xx` | Nothing changed. If an older version was used, send the restore ELF. |
| `cannot change ...` or `unexpected param.json` | The message says whether anything was changed. Please report it. |

### Undo

Send `PPSA01547-please-wait-fix-restore.elf`, then restart the PS5. Every file the fix changed goes back to
its backup. It also undoes the old 1.0 test build.

### Without a payload

The same change by FTP:

1. Download `/system_data/priv/appmeta/PPSA01547/param.json` and keep a copy.
2. Change `"attributePub": 4` to `"attributePub": 6`.
3. Upload it to the same place and restart the PS5.

## What it changes

Only these files, and only the ones that exist:

| File | Used for |
|---|---|
| `/system_data/priv/appmeta/PPSA01547/param.json` | read when the game starts (internal SSD and M.2) |
| `/system_data/priv/appmeta/external/PPSA01547/param.json` | the same, for USB extended storage |
| `/user/appmeta/PPSA01547/param.json` | the home screen's copy |
| `/user/appmeta/external/PPSA01547/param.json` | the same, for USB extended storage |

In each file only the number after `"attributePub"` is replaced. Every other byte stays as it was. Before a
file is changed, the original is saved next to it as `param.json.pleasewaitfix.bak`. An existing backup is
never overwritten.

The copies read at game start are done first. If none exists, or one of them cannot be changed, the payload
stops and reports it before it touches anything else. Nothing else on the console is read or written, and
no game files are included in this repository.

## Why the backport folder cannot fix this

When a package is installed, the console stores copies of its `param.json`. At game start the system
software reads the copy in `/system_data/priv/appmeta/<TITLE_ID>/` and hands the settings to the kernel
before the package is mounted. ShadowMount Plus adds the files from `/data/homebrew/backports` later,
just before the game process starts. So a `param.json` in the backport folder is never the one the kernel
sees, and the stored copy has to be changed on the console.

On a console with the problem, the kernel log shows this when the game is started:

```
sce_apr_app_conf_ready() ... attributePub=4
allocate_pkg_g6metadata_memory() ... error=28
mountppfs() ... error=28
```

The package never mounts, the game's `eboot.bin` is never started, and the screen stays on "Please wait...".
After the fix and a restart the first line should read `attributePub=6`.

What is and is not known:

- Where the setting is read from was traced in the system software (SceShellCore 7.61:
  `getAppInfoFromDB` -> `GetAppSysParamFilePath` -> `readJsonFile`).
- That the fix works was confirmed by testing on a console.
- What each bit of `attributePub` means inside the kernel is not decoded. The value 6 was first used for
  the earlier GTA VI version (`PPSA38500`) by the payload shipped with the community "B4" backport; this
  project is an independent implementation.
- The firmware 5.00 limit is taken from that earlier payload's instructions. Below 5.00 the payload changes
  nothing.

## Build

Needs the [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk) (v0.50 is what the releases use).

```
make PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
```

This writes a fix and a restore ELF for each title ID into `build/`.

`make TITLES=PPSAxxxxx` builds the same payload for another title ID. That is untested: nothing here says
another game needs this setting.

### Tests

```
make test
```

The tests run on a PC with gcc; they need no console and no SDK. They cover the text edit (only the number
changes, bad or unexpected files are refused) and the file handling (backups, repeat runs, restore, a
console that already ran 1.0, missing files). `tests/sample_param.json` is a made-up file, not a game file.

## Files

- `src/attrpub_edit.c` - the text edit, with no console calls.
- `src/main.c` - the payload: which files, backups, checked write, messages. Built with `-DRESTORE` it is
  the undo payload.
- `tests/` - PC tests and a stand-in for the SDK header.

## Credits

- [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) by John Törnblom and contributors.
- The author of the "B4" GTA VI backport, whose payload first used `attributePub` 6 for `PPSA38500`.
- ShadowMount Plus, which this fix is meant to be used with.

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).

This project is not affiliated with Sony Interactive Entertainment or Rockstar Games. Use it at your own
risk.
