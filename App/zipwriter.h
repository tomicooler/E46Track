#ifndef ZIPWRITER_H
#define ZIPWRITER_H

#include <QByteArray>
#include <QDateTime>
#include <QIODevice>
#include <QString>

#include <cstdint>
#include <vector>

// Streaming uncompressed (STORE, method 0) ZIP archive writer with automatic
// ZIP64 extension when entry counts exceed 65,534 or offsets/sizes exceed 4 GiB.
class ZipWriter {
public:
  static constexpr uint16_t kDefaultFileMode = 0100644;
  static constexpr uint16_t kExecutableFileMode = 0100755;

  explicit ZipWriter(QIODevice *device);

  void setForceZip64(bool force) { m_forceZip64 = force; }

  bool addFile(const QString &name, const QByteArray &data,
               uint16_t unixMode = kDefaultFileMode,
               const QDateTime &timestamp = QDateTime::currentDateTime());

  bool finish();

  int entryCount() const { return static_cast<int>(m_entries.size()); }
  bool isFinished() const { return m_finished; }
  QString errorString() const { return m_error; }

  static uint32_t crc32(const char *data, qsizetype size);

private:
  struct Entry {
    QByteArray nameUtf8;
    uint32_t crc32{};
    uint64_t size{};
    uint64_t localHeaderOffset{};
    uint16_t dosTime{};
    uint16_t dosDate{};
    uint16_t unixMode{kDefaultFileMode};
  };

  bool writeRaw(const char *data, qsizetype size);
  bool writeBytes(const QByteArray &bytes);

  QIODevice *m_device{nullptr};
  std::vector<Entry> m_entries;
  uint64_t m_offset{0};
  bool m_finished{false};
  bool m_forceZip64{false};
  QString m_error;
};

#endif // ZIPWRITER_H
