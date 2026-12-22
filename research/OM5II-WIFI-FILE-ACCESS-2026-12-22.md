# OMKit files over the camera's Wi-Fi (E148 1.1)

Question: can a phone or computer pull logs, delete and replace `OMKIT` files over Wi-Fi instead of USB?
**Static reading only; nothing here has been tried on a camera.**

## How the camera's Wi-Fi server is built

- Component `0x106` holds a Linux image (squashfs at `0x1b6ffe0`, LZO). It runs `lighttpd` on port 80 (192.168.0.10).
  Only GET and POST are allowed; `server.max-request-size` is 4096 (KB).
- `.cgi` requests go through `/var/www/fcgi-bin/isc_cgi` to the main CPU: dispatcher `0x61411197`, which picks a table by Wi-Fi mode.
  Play mode: `0x615247e8`, 40 rows of {name, handler, method (1 GET, 2 POST), largest body}.
- File requests go to `/var/www/fcgi-bin/isc_file`, chosen by extension: JPG, WAV, ORI, ORF, MPO, MOV, AVI, **LOG**, SNS.

## Reading: a log can probably be fetched with no new code

`isc_file` main (`0x2694`..`0x2afc`) builds the path as drive + `:` + the request path with `/` turned into `\`, reads the
attributes and sends the file. It does not check for `DCIM`. So `http://192.168.0.10/OMKIT/LOG/CORE.LOG` should return the log on stock
firmware. Not read: whether the main CPU's side of the file service adds a check of its own. A browser request settles it.
Other OMKit types (`.BIN`, `.DSP`, `.ISP`, `.GRN`) are not mapped, so they are not served.

### First try, 2026-12-22: the owner's browser timed out

Cause not known yet. What the firmware says:

- The smartphone hotspot's address is a constant, 192.168.0.10 (`0x61534b80`), clients from .3 (`0x61534c74`). In the other mode, where
  the camera joins a router, the address comes from DHCP.
- `/etc/init.d/wifi` starts `lighttpd` with the Wi-Fi itself; no step by OM's app, and no header check found in the server or its two helpers.
- `isc_file` waits for the main CPU without a time limit (`0x86dc`: -1). So a file request the main CPU does not answer looks like
  a browser timeout, not an error page.
- Possible, not in the firmware: a phone sending the request over mobile data because the hotspot has no internet.
- To separate them: `get_caminfo.cgi` answers = the network is right and the file request hangs; then try `switch_cammode.cgi?mode=play` first.

## Listing, deleting, writing: not for OMKit files in stock

- `get_imglist.cgi` (`0x61412aa3`, path check `0x614160d2`) answers only for `/`, `/DCIM` and a folder directly in it.
- `exec_erase.cgi` (`0x6142f320`) hands a playback object to the playback application; it looks limited to photos (inferred).
- No stock command found writes a file of the caller's choice. POST uploads exist for GPS data (`0x19000` bytes at most), saved
  camera settings (`send_partialmysetdata.cgi`) and firmware (`fwup_*`). `get_caminfo` advertises 1,048,576 bytes as the largest body.
  The `fwup_*` commands must never be used or changed for this.

## What an extension would add (proposal)

- Own `.cgi` commands for list, read, write and delete, confined to `\OMKIT` and a staging folder. Hook: the dispatcher or a table
  row, claimed through the broker. The sender page can be served by the camera too, so a phone and a computer need only a browser.
- The largest file in card 0036 is 589,888 bytes and the whole card 4.8 MB (45 files): each file fits in one request.
- Update: upload everything to a staging folder, check sizes and checksums, only then swap folders, then a clean power-off. A drop
  during the upload leaves the running `OMKIT` untouched. A stop inside the swap leaves a card without OMKit: a stock start, then
  USB or a card reader to repair.
- Open: heap and stack room in the Wi-Fi task, a card write while OMKit logs, and the old run outliving its files
  (OM5II-USB-COPY-OLD-FILES-2026-12-22.md).

## Order

1. Owner opens the log address in a browser on the camera's Wi-Fi.
2. Extension with list, read and staged upload; host tests, then OM-Emu for the handlers (OM-Emu has no Wi-Fi).
3. Swap and delete.
