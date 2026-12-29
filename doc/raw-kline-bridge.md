# Raw K-Line Bridge How-To (`ser2net` / `socat` / DIY UART)

E46Track's **`Raw K-Line`** protocol mode (available on both **WiFi** and **Bluetooth**) sends raw BMW DS2 / KWP-over-DS2 bytes directly without any `CanAdapterElm` binary header.

This lets you:
1. Share a standard **USB K+DCAN cable** plugged into a Raspberry Pi or Linux laptop over WiFi to E46Track on Android using **`ser2net`** or **`socat`**.
2. Use a DIY transparent **ESP32 / ESP8266 / HC-05 + K-Line transceiver (L9637D / SI9241)** bridge configured at `9600 baud, 8E1`.

---

## 1. Prerequisites (Linux / Raspberry Pi with USB K+DCAN Cable)

1. Plug in your FTDI USB K+DCAN cable (Pin 7+8 bridged for DME + DSC, or unbridged for DME only) and confirm it appears as `/dev/ttyUSB0`.
2. Ensure your user has serial port permissions:
   ```bash
   # Arch Linux:
   sudo usermod -aG uucp "$USER"
   # Debian / Ubuntu / Raspberry Pi OS:
   sudo usermod -aG dialout "$USER"
   ```
3. **Set FTDI `latency_timer` to `1` ms** (the default `16` ms adds significant latency on every K-Line frame):
   ```bash
   echo 1 | sudo tee /sys/bus/usb-serial/devices/ttyUSB0/latency_timer
   ```
   To persist across reboots, install the udev rule in `raspberry/42-latency-ttyUSB0.rules` + `raspberry/latency_fixer.sh`.

---

## 2. Option A — `ser2net` (Recommended for Raspberry Pi / Persistent Setup)

`ser2net` runs cleanly as a `systemd` service, automatically reconnects clients, and supports `TCP_NODELAY`.

### Install
```bash
# Arch Linux:
sudo pacman -S ser2net
# Debian / Ubuntu / Raspberry Pi OS:
sudo apt install ser2net
```

### Configuration (`ser2net` 4.x — `/etc/ser2net.yaml`)
```yaml
connection: &e46kline
  accepter: tcp,35000
  enable: on
  options:
    kickolduser: true
    nodelay: true
  connector: serialdev,/dev/ttyUSB0,9600E81,local
```
- `9600E81` = **9600 baud, Even parity, 8 data bits, 1 stop bit** (required by BMW DS2!).
- `nodelay: true` = enables `TCP_NODELAY` on the bridge side as well.
- `kickolduser: true` = allows your phone to reconnect immediately without waiting for a stale TCP socket to time out.

*(Legacy `ser2net` 3.x `/etc/ser2net.conf` equivalent:)*
```text
35000:raw:0:/dev/ttyUSB0:9600 8DATABITS EVEN 1STOPBIT LOCAL
```

### Enable & Start
```bash
sudo systemctl enable --now ser2net
```

---

## 3. Option B — `socat` (Zero-Config One-Liner for Quick Testing)

Great for quick testing from a laptop or Raspberry Pi without editing config files:

```bash
# Install if needed: sudo pacman -S socat  (or: sudo apt install socat)
socat \
  TCP-LISTEN:35000,reuseaddr,fork,nodelay \
  FILE:/dev/ttyUSB0,b9600,cs8,parenb,-parodd,-cstopb,raw,echo=0
```
- `b9600,cs8,parenb,-parodd,-cstopb,raw,echo=0` configures `/dev/ttyUSB0` to **9600 baud, 8E1, raw mode**.
- `nodelay` disables Nagle's algorithm.
- Press `Ctrl+C` to stop when finished.

---

## 4. Connecting from E46Track (WiFi -> Raw K-Line)

1. Connect your Android phone and the Raspberry Pi / laptop to the same WiFi network (or your phone's hotspot).
2. In E46Track, open **Settings -> WiFi**:
   - **Protocol**: **`Raw K-Line`**
   - **Host**: IP address of your Raspberry Pi / laptop (e.g., `192.168.43.227`)
   - **Port**: `35000`
   - Tap **Connect**.
3. Open **Settings -> Configuration** -> **Request Delay**:
   - Because the K-Line cable itself is driving the bus directly (unlike Deep OBD's microcontroller), set **Request Delay** to **`5–15 ms`** (default `10 ms` is a good starting point; `0 ms` can work on some cables/cars, raise slightly if you see timeouts).
   - E46Track automatically filters the half-duplex K-Line TX echo returned by the USB cable.

---

## 5. Option C — DIY Bluetooth / WiFi UART-to-K-Line Bridge

If you build your own transparent bridge (e.g., **ESP32** or **HC-05** wired to an **L9637D** / **SI9241** / **MC33290** K-Line transceiver):
- Configure the microcontroller/Bluetooth UART facing the K-Line transceiver to **`9600 baud, 8E1`** (Even parity, 1 stop bit).
- Forward bytes transparently over **Classic Bluetooth SPP** (UUID `00001101-0000-1000-8000-00805F9B34FB`) or a raw **TCP socket**.
- In E46Track, choose **`Raw K-Line`** on the **Bluetooth** or **WiFi** page and tune **Request Delay** (`5–15 ms`) in **Configuration**.
