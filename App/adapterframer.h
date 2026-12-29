#ifndef ADAPTERFRAMER_H
#define ADAPTERFRAMER_H

#include <QByteArray>
#include <QObject>

// Encapsulates outgoing DS2/KWP-over-DS2 payloads for different OBD adapter
// firmwares.
//
// DeepObdKline implements Ulrich Holeschak's CanAdapterElm K-Line binary
// telegram (used by both Deep OBD Bluetooth adapters and WiFi K+DCAN adapters
// listening on TCP port 35000):
//   [0x00]          Custom adapter telegram escape marker
//   [0x02]          Telegram type: K-Line (0x01 = CAN)
//   [0x12, 0xC0]    kline_baud / 2 big-endian (0x12C0 << 1 = 9600 baud)
//   [0x21]          kline_flags1 = KLINEF1_NO_ECHO (0x20) | KLINEF1_PARITY_EVEN
//                   (0x01) -> 8E1 with adapter-side echo suppression
//   [0x00]          kline_flags2
//   [0x00]          kline_interbyte (0 ms)
//   [0x3C]          kline_kwp1281_to (60 ms)
//   [len_hi,len_lo] 16-bit big-endian payload length
//   [payload...]    Raw DS2 / KWP-over-DS2 bytes
//   [sum8]          8-bit additive checksum of all preceding bytes
class AdapterFramer {
  Q_GADGET

public:
  enum Protocol {
    RawKline = 0,
    DeepObdKline = 1,
    StnPtCan = 2,
  };
  Q_ENUM(Protocol)

  static QByteArray frame(Protocol protocol, const QByteArray &payload) {
    if (protocol == RawKline || protocol == StnPtCan) {
      return payload;
    }

    QByteArray framed;
    framed.reserve(10 + payload.size() + 1);
    framed.append(QByteArray::fromHex("000212c02100003c"));
    const quint16 len = static_cast<quint16>(payload.size());
    framed.append(static_cast<char>((len >> 8) & 0xFF));
    framed.append(static_cast<char>(len & 0xFF));
    framed.append(payload);

    char checksum = 0;
    for (char b : framed) {
      checksum += b;
    }
    framed.append(checksum);
    return framed;
  }

  static Protocol fromInt(int value) {
    if (value == static_cast<int>(RawKline)) {
      return RawKline;
    }
    if (value == static_cast<int>(StnPtCan)) {
      return StnPtCan;
    }
    return DeepObdKline;
  }
};

#endif // ADAPTERFRAMER_H
