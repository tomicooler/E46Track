#ifndef DS2MESSAGE_H
#define DS2MESSAGE_H

#include <QByteArray>
#include <QList>

#include <optional>

struct DS2Message {
  explicit DS2Message(const QByteArray &ecu, const QByteArray &data)
      : ecu(ecu), length(ecu.size() == 1 ? ecu.size() + 1 + data.size() + 1
                                         : data.size()),
        data(data), checksum(length) {
    for (const auto b : ecu)
      checksum ^= b;
    for (const auto b : data)
      checksum ^= b;
    serialized += ecu;
    serialized += length;
    serialized += data;
    serialized += checksum;
  }

  QByteArray ecu;
  quint8 length{0};
  QByteArray data;
  char checksum{'\0'};
  QByteArray serialized;
};

class DS2Parser {
public:
  std::optional<DS2Message> parse(QByteArray &data) {
    // [ECU ADDRESS] [LENGTH] [DATA1] [DATAN] [CHECKSUM]
    while (data.size() >= 3) {
      int ecuSize = 0;
      for (const auto &ecu : knownLongEcus) {
        if (data.startsWith(ecu)) {
          ecuSize = ecu.size();
          break;
        }
      }
      if (ecuSize == 0) {
        if (knownShortEcus.contains(data.at(0))) {
          ecuSize = 1;
        } else {
          // Discard unrecognized leading noise bytes immediately instead of
          // misinterpreting the following byte (e.g. 0xB8 = 184 of a DSC
          // frame) as a huge 1-byte ECU packet length and stalling until
          // timeout.
          data.remove(0, 1);
          continue;
        }
      }

      if (data.size() < ecuSize + 1)
        return std::nullopt;

      const int atEcuSize = static_cast<quint8>(data.at(ecuSize));

      // Valid DME (0x12) DS2 frames are at most 94 bytes (0x0b13 speed reply);
      // rejecting > 100 prevents a stray 0x12 before a 0xB8 DSC header from
      // stalling the parser waiting for 184 bytes.
      if (ecuSize == 1 && (atEcuSize < 3 || atEcuSize > 100)) {
        data.remove(0, 1);
        continue;
      }

      const int packetSize =
          ecuSize == 1 ? atEcuSize : ecuSize + atEcuSize + 2;
      const int dataSize = ecuSize == 1 ? atEcuSize - ecuSize - 2 : atEcuSize;

      if (data.size() < packetSize)
        return std::nullopt;

      char checksum = 0;
      for (int i = 0; i < packetSize - 1; ++i)
        checksum ^= data.at(i);

      if (checksum != data.at(packetSize - 1)) {
        data.remove(0, 1);
        continue;
      }

      const QByteArray msg = data.left(packetSize);
      data.remove(0, packetSize);

      return DS2Message{msg.mid(0, ecuSize), msg.mid(ecuSize + 1, dataSize)};
    }

    return std::nullopt;
  }

private:
  QList<char> knownShortEcus{static_cast<char>(0x12)};
  QList<QByteArray> knownLongEcus{QByteArray::fromHex("b829f1"),
                                  QByteArray::fromHex("b8f129")};
};

#endif // DS2MESSAGE_H
