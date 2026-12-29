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
      const int ecuSize = [&]() -> int {
        for (const auto &ecu : knownLongEcus) {
          if (data.startsWith(ecu))
            return ecu.size();
        }
        return 1;
      }();

      if (data.size() < ecuSize + 1)
        return std::nullopt;

      const int atEcuSize = static_cast<quint8>(data.at(ecuSize));

      if (ecuSize == 1 && atEcuSize < 3) {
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
  QList<QByteArray> knownLongEcus{QByteArray::fromHex("b829f1"),
                                  QByteArray::fromHex("b8f129")};
};

#endif // DS2MESSAGE_H
