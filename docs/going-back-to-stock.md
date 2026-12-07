# Going back to the stock firmware

NeoDial never installs a stock image through its own updater. The way back to stock is through the Neo's **recovery mode**, which the chip itself provides: a computer can read and write the firmware directly over USB.

There are two ways to do it:

- **Your own backup** (Windows, macOS, Linux). Before installing NeoDial, save the stock firmware from your own player. To go back, write that backup to the player. Steps 1 to 4 below.
- **Fosi Audio's official stock firmware** (Windows). Fosi Audio has allowed NeoDial to pass on their recovery package, and every release from 1.2.0 carries it. See [Fosi Audio's official stock firmware](#fosi-audios-official-stock-firmware).

Take your own backup even though Fosi's package exists: it's the exact firmware your player came with, and it works from any computer.

The same steps also rescue a player that won't start: write your backup, or a NeoDial slot image, the same way.

Recovery-mode writes go below the file system. A wrong command can leave the player unable to start until a later write succeeds. Follow these steps exactly and don't run any other command. Recovery mode itself is part of the chip and can't be overwritten, so a player can always be written again.

## What you need

- A data USB cable (not charge-only), in a port on the computer itself, not a hub. Recovery-mode connections through hubs drop out.
- The patched `rkdeveloptool`. Build it as described in EchoPod's guide: [Build the patched rkdeveloptool](https://github.com/BasilSkyWalk/echopod/blob/main/docs/device-recovery.md#1-build-the-patched-rkdeveloptool-once). The Neo uses the same chip family as the Echo Mini, and the same tool works. Don't use any other `rkdeveloptool` binary.
- On Windows, the WinUSB driver for recovery mode (below).

## 1. Enter recovery mode

1. Switch the Neo off: hold Power for 2 seconds.
2. Hold **Vol +, Vol − and OK** together.
3. Still holding, plug in the USB cable. Let go after 2–3 seconds.
4. The screen stays black. That's expected.

### Windows only: the driver (once per computer)

1. With the Neo in recovery mode, Windows lists a device with USB vendor ID `2207` and no driver.
2. Run [Zadig](https://github.com/pbatard/libwdi/releases) and allow the admin prompt.
3. Options → List All Devices. Pick the entry whose USB ID starts with `2207`. Check the numbers: replacing another device's driver breaks that device.
4. Set the target to WinUSB and click Install Driver.

Only recovery mode uses this ID, so the Neo's normal USB drives are unaffected.

## 2. Check the connection

From the folder that holds `rkdeveloptool`:

```sh
./rkdeveloptool ld
./rkdeveloptool td
```

Continue only if `ld` lists the device and `td` says `Test Device OK.` If it doesn't connect, unplug, try another port on the computer itself, and enter recovery mode again.

## 3. Back up the stock firmware (before installing NeoDial)

The Neo keeps two copies of its firmware, called slots. Each is 26,624 sectors (13 MiB): slot 1 starts at sector 0 and slot 2 at sector 30720. Read both:

```sh
./rkdeveloptool rl 0 26624 neo_slot1_stock.bin
./rkdeveloptool rl 30720 26624 neo_slot2_stock.bin
```

Each file must be exactly 13,631,488 bytes. On the player tested, the two were identical. Keep both files somewhere safe, and don't share them: they're Fosi's firmware.

Then leave recovery mode with `./rkdeveloptool rd`. If the screen stays black, hold Power for a few seconds.

## 4. Write the stock firmware back

1. **First, delete every `DP3_Vnnn.IMG` from the Neo's internal storage.** Connect it while NeoDial runs and check the top level of the internal drive. The stock firmware installs any `DP3_V` image it finds, so a leftover NeoDial image would put NeoDial straight back.
2. Enter recovery mode (step 1) and check the connection (step 2).
3. Write slot 2 first, then slot 1:

   ```sh
   ./rkdeveloptool wl 30720 neo_slot2_stock.bin
   ./rkdeveloptool wl 0 neo_slot1_stock.bin
   ```

4. Read both slots back and compare them with the backups:

   ```sh
   ./rkdeveloptool rl 30720 26624 check2.bin
   ./rkdeveloptool rl 0 26624 check1.bin
   ```

   `check1.bin` must equal `neo_slot1_stock.bin` and `check2.bin` must equal `neo_slot2_stock.bin`, byte for byte (`cmp` on macOS and Linux; `fc /b` in a Windows command prompt). If either differs, write that slot again.
5. `./rkdeveloptool rd`. The stock firmware starts. If the screen stays black, hold Power for a few seconds.

NeoDial's files on the microSD card (the hidden `.echo` folder) are left behind; delete them if you like.

## Fosi Audio's official stock firmware

Each NeoDial release from 1.2.0 includes `Fosi-DAP-Neo-official-stock-firmware-V162.rar`. It is **the official Fosi Audio firmware and flashing tool**, exactly as Fosi Audio supplied it, passed on with their permission. It is not part of NeoDial and NeoDial's licence doesn't cover it.

**Use it only in an emergency**: to recover a player that won't start, or to go back to stock because something went wrong. It isn't a firmware update.

The package is for Windows. It holds:

- `Firmware\FirmwareV162.img`, the stock firmware.
- `RKDevelopTool.exe`, the chip maker's tool that writes it.
- `usb_driver`, the driver the tool needs.
- `RKDevelopToolQuickStartGuide.docx`, Fosi's instructions with pictures.

Follow Fosi's guide. In short:

1. If the player still starts, delete every `DP3_Vnnn.IMG` from its internal storage first, as in step 4 above.
2. Install the driver from `usb_driver` for your version of Windows. Fosi's guide says Windows 10 and 11 need driver signature enforcement turned off for this.
3. Open `RKDevelopTool.exe` and choose `FirmwareV162.img`.
4. Switch the Neo off, hold **Vol +**, and plug it in. Let go when the tool reports a loader device. The screen stays black.
5. Click Upgrade and wait for it to finish.
6. If the Neo doesn't restart, unplug it and press the reset button between the USB-C port and the headphone jack with a pin, then switch it on.

This is Fosi's own method, and it's separate from the `rkdeveloptool` steps above. It uses a different Windows driver for the same recovery-mode device, so a computer set up with Zadig for `rkdeveloptool` needs Fosi's driver installed before their tool will see the player.

## Writing NeoDial directly

If the player won't start and you'd rather go to NeoDial than stock, every release also has `neo_slot.bin`, the slot image. Write it the same way as step 4, to both slots:

```sh
./rkdeveloptool wl 30720 neo_slot.bin
./rkdeveloptool wl 0 neo_slot.bin
```

Read both slots back and compare each with `neo_slot.bin`, then `./rkdeveloptool rd`.
