#ifndef CANFRAME_H
#define CANFRAME_H

#include <QByteArray>
#include <QtGlobal>

struct CanFrame {
  quint32 id{0};
  QByteArray data;

  bool operator==(const CanFrame &other) const {
    return id == other.id && data == other.data;
  }
};

#endif // CANFRAME_H
