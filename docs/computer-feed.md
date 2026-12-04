# Feed a computer from the receiver

The receiver can send decoded **DF11** and **DF17** Mode S frames to
dump1090 or readsb. Frames use the standard AVR form `*8D...;` on the
raw-input port (default TCP `30001`).

Two transports are available:

- **USB serial + host bridge**: works on the Cardputer ADV and T3-S3. The
  host bridge reads the receiver console and forwards frames to the computer.
- **WiFi TCP**: Cardputer ADV only by default. The receiver connects to the
  computer's raw-input port and sends frames without a USB cable.

Both can run at the same time.

## USB serial

Build the host tools:

```sh
cmake -S host -B host/build -DCMAKE_BUILD_TYPE=Release
cmake --build host/build
```

Start dump1090 or readsb with its raw-input listener:

```sh
dump1090-fa --net-only --net-ri-port 30001
# or
readsb --net-only --net-ri-port 30001
```

Then connect the receiver and run:

```sh
host/build/adsbfeed --port /dev/ttyACM0
```

Use the actual serial port. On macOS it usually looks like
`/dev/cu.usbmodem...`; on Linux `/dev/ttyACM0` or `/dev/ttyUSB0`.

`adsbfeed` sends `feed avr` to the receiver, forwards AVR lines to
`127.0.0.1:30001`, and sends `feed off` when it exits. Use `--host` and
`--tcp-port` if dump1090 runs on another machine.

## WiFi TCP

Configure the network once from the receiver console. The console is the
same USB serial port used by the normal receiver commands:

```text
wifi ssid MyNetwork
wifi pass mypassword
feed wifi 192.168.1.50 30001
```

`192.168.1.50` is the computer running dump1090/readsb. The receiver joins
the WiFi network and connects to that computer's raw-input port. Allow
inbound TCP `30001` in the computer's firewall.

Settings persist in NVS. If both WiFi credentials and a feed target are
saved, the feed starts automatically on the next boot.

Commands:

| Command | Action |
| --- | --- |
| `wifi ssid <text>` | Save the WiFi SSID (text may contain spaces) |
| `wifi pass <text>` | Save the WiFi password |
| `wifi status` | Show WiFi and feed state without the password |
| `feed wifi <host> [port]` | Start the WiFi feed, default port `30001` |
| `feed avr` | Stream AVR frames on the USB console |
| `feed off` | Stop USB and WiFi feeds; forget the WiFi feed target |
| `feed status` | Show feed state and frame/drop counters |
| `status` | Full receiver status, including feed and WiFi counters |

`feed off` keeps the WiFi credentials but removes the saved feed target, so
the receiver will not reconnect on the next boot. Use `feed wifi ...` again
to re-enable it.

## Viewing aircraft

Any dump1090/readsb-compatible viewer works, for example:

```sh
view1090-fa --net-bo-port 30005
```

or connect tar1090 to dump1090's standard ports.

## Limitations

- AVR frames do not carry RSSI or timestamps. MLAT needs Beast-format
  timestamps.
- Only DF11 and DF17 are emitted. The receiver does not decode DF18/TIS-B.
- WiFi increases power consumption. Use `feed off` when running on battery.
- WiFi credentials are stored in plaintext in NVS. Prefer a guest network.
- The `adsbfeed` helper is built for macOS/Linux. Windows users can run it
  in WSL or use any script that reads `*HEX;` lines from the serial console
  and writes them to `host:30001`.
- On the T3-S3 the WiFi feed is disabled by default to keep the app inside
  its flash partition. The USB feed works there without any extra size.
