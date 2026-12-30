#include "zipwriter.h"

#include <QDate>
#include <QTime>

#include <algorithm>
#include <array>

namespace {

constexpr uint32_t kSigLocalFileHeader = 0x04034b50;
constexpr uint32_t kSigCentralDirHeader = 0x02014b50;
constexpr uint32_t kSigZip64Eocd = 0x06064b50;
constexpr uint32_t kSigZip64EocdLocator = 0x07064b50;
constexpr uint32_t kSigEocd = 0x06054b50;
constexpr uint16_t kZip64ExtraHeaderId = 0x0001;
constexpr uint16_t kFlagUtf8 = 0x0800;
constexpr uint16_t kMethodStore = 0;
constexpr uint16_t kVersion20 = 20;
constexpr uint16_t kVersion45 = 45;
constexpr uint16_t kHostUnix = 3;
constexpr uint16_t kMaxUint16 = 0xFFFF;
constexpr uint32_t kMaxUint32 = 0xFFFFFFFFu;

void appendLe16(QByteArray &out, uint16_t value) {
  out.append(static_cast<char>(value & 0xFF));
  out.append(static_cast<char>((value >> 8) & 0xFF));
}

void appendLe32(QByteArray &out, uint32_t value) {
  out.append(static_cast<char>(value & 0xFF));
  out.append(static_cast<char>((value >> 8) & 0xFF));
  out.append(static_cast<char>((value >> 16) & 0xFF));
  out.append(static_cast<char>((value >> 24) & 0xFF));
}

void appendLe64(QByteArray &out, uint64_t value) {
  appendLe32(out, static_cast<uint32_t>(value & 0xFFFFFFFFu));
  appendLe32(out, static_cast<uint32_t>((value >> 32) & 0xFFFFFFFFu));
}

std::array<uint32_t, 256> makeCrc32Table() {
  std::array<uint32_t, 256> table{};
  for (uint32_t i = 0; i < 256; ++i) {
    uint32_t crc = i;
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 1u) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
    }
    table[i] = crc;
  }
  return table;
}

void encodeDosDateTime(const QDateTime &dt, uint16_t &dosTime,
                       uint16_t &dosDate) {
  const QDateTime local = dt.isValid() ? dt : QDateTime::currentDateTime();
  const QTime t = local.time();
  const QDate d = local.date();
  const int year = std::clamp(d.year(), 1980, 2107);
  dosTime = static_cast<uint16_t>(((t.hour() & 0x1F) << 11) |
                                  ((t.minute() & 0x3F) << 5) |
                                  ((t.second() / 2) & 0x1F));
  dosDate = static_cast<uint16_t>((((year - 1980) & 0x7F) << 9) |
                                  ((d.month() & 0x0F) << 5) | (d.day() & 0x1F));
}

} // namespace

ZipWriter::ZipWriter(QIODevice *device) : m_device(device) {}

uint32_t ZipWriter::crc32(const char *data, qsizetype size) {
  static const auto kTable = makeCrc32Table();
  uint32_t crc = 0xFFFFFFFFu;
  const auto *bytes = reinterpret_cast<const unsigned char *>(data);
  for (qsizetype i = 0; i < size; ++i) {
    crc = kTable[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8);
  }
  return crc ^ 0xFFFFFFFFu;
}

bool ZipWriter::addFile(const QString &name, const QByteArray &data,
                        uint16_t unixMode, const QDateTime &timestamp) {
  if (m_finished) {
    m_error = QStringLiteral("ZIP archive already finalized");
    return false;
  }
  if (!m_device || !m_device->isOpen() || !m_device->isWritable()) {
    m_error = QStringLiteral("ZIP output device is not writable");
    return false;
  }

  const QByteArray nameUtf8 = name.toUtf8();
  if (nameUtf8.isEmpty() || nameUtf8.size() > kMaxUint16) {
    m_error = QStringLiteral("Invalid ZIP entry filename");
    return false;
  }

  Entry entry;
  entry.nameUtf8 = nameUtf8;
  entry.crc32 = crc32(data.constData(), data.size());
  entry.size = static_cast<uint64_t>(data.size());
  entry.localHeaderOffset = m_offset;
  encodeDosDateTime(timestamp, entry.dosTime, entry.dosDate);
  entry.unixMode = unixMode;

  const bool needsEntrySize64 = m_forceZip64 || entry.size >= kMaxUint32;
  QByteArray extra;
  if (needsEntrySize64) {
    appendLe16(extra, kZip64ExtraHeaderId);
    appendLe16(extra, 16);
    appendLe64(extra, entry.size);
    appendLe64(extra, entry.size);
  }

  QByteArray header;
  header.reserve(30 + nameUtf8.size() + extra.size());
  appendLe32(header, kSigLocalFileHeader);
  appendLe16(header, needsEntrySize64 ? kVersion45 : kVersion20);
  appendLe16(header, kFlagUtf8);
  appendLe16(header, kMethodStore);
  appendLe16(header, entry.dosTime);
  appendLe16(header, entry.dosDate);
  appendLe32(header, entry.crc32);
  appendLe32(header, needsEntrySize64 ? kMaxUint32
                                      : static_cast<uint32_t>(entry.size));
  appendLe32(header, needsEntrySize64 ? kMaxUint32
                                      : static_cast<uint32_t>(entry.size));
  appendLe16(header, static_cast<uint16_t>(nameUtf8.size()));
  appendLe16(header, static_cast<uint16_t>(extra.size()));
  header.append(nameUtf8);
  header.append(extra);

  if (!writeBytes(header) || !writeBytes(data)) {
    return false;
  }

  m_entries.push_back(std::move(entry));
  return true;
}

bool ZipWriter::finish() {
  if (m_finished) {
    return true;
  }
  if (!m_device || !m_device->isOpen() || !m_device->isWritable()) {
    m_error = QStringLiteral("ZIP output device is not writable");
    return false;
  }

  const uint64_t cdOffset = m_offset;
  for (const Entry &entry : m_entries) {
    const bool needSize64 = m_forceZip64 || entry.size >= kMaxUint32;
    const bool needOffset64 =
        m_forceZip64 || entry.localHeaderOffset >= kMaxUint32;
    const bool needZip64 = needSize64 || needOffset64;

    QByteArray extra;
    if (needZip64) {
      const uint16_t payloadBytes =
          static_cast<uint16_t>((needSize64 ? 16 : 0) + (needOffset64 ? 8 : 0));
      appendLe16(extra, kZip64ExtraHeaderId);
      appendLe16(extra, payloadBytes);
      if (needSize64) {
        appendLe64(extra, entry.size);
        appendLe64(extra, entry.size);
      }
      if (needOffset64) {
        appendLe64(extra, entry.localHeaderOffset);
      }
    }

    const uint16_t version = needZip64 ? kVersion45 : kVersion20;
    QByteArray cd;
    cd.reserve(46 + entry.nameUtf8.size() + extra.size());
    appendLe32(cd, kSigCentralDirHeader);
    appendLe16(cd, static_cast<uint16_t>((kHostUnix << 8) | version));
    appendLe16(cd, version);
    appendLe16(cd, kFlagUtf8);
    appendLe16(cd, kMethodStore);
    appendLe16(cd, entry.dosTime);
    appendLe16(cd, entry.dosDate);
    appendLe32(cd, entry.crc32);
    appendLe32(cd, needSize64 ? kMaxUint32 : static_cast<uint32_t>(entry.size));
    appendLe32(cd, needSize64 ? kMaxUint32 : static_cast<uint32_t>(entry.size));
    appendLe16(cd, static_cast<uint16_t>(entry.nameUtf8.size()));
    appendLe16(cd, static_cast<uint16_t>(extra.size()));
    appendLe16(cd, 0); // file comment length
    appendLe16(cd, 0); // disk number start
    appendLe16(cd, 0); // internal file attributes
    appendLe32(cd, static_cast<uint32_t>(entry.unixMode) << 16);
    appendLe32(cd, needOffset64
                       ? kMaxUint32
                       : static_cast<uint32_t>(entry.localHeaderOffset));
    cd.append(entry.nameUtf8);
    cd.append(extra);

    if (!writeBytes(cd)) {
      return false;
    }
  }

  const uint64_t cdSize = m_offset - cdOffset;
  const uint64_t count = m_entries.size();
  const bool needZip64Eocd = m_forceZip64 || count >= kMaxUint16 ||
                             cdSize >= kMaxUint32 || cdOffset >= kMaxUint32;

  if (needZip64Eocd) {
    const uint64_t zip64EocdOffset = m_offset;
    QByteArray z64;
    z64.reserve(56 + 20);
    // ZIP64 End of Central Directory Record
    appendLe32(z64, kSigZip64Eocd);
    appendLe64(z64, 44);
    appendLe16(z64, static_cast<uint16_t>((kHostUnix << 8) | kVersion45));
    appendLe16(z64, kVersion45);
    appendLe32(z64, 0);
    appendLe32(z64, 0);
    appendLe64(z64, count);
    appendLe64(z64, count);
    appendLe64(z64, cdSize);
    appendLe64(z64, cdOffset);

    // ZIP64 End of Central Directory Locator
    appendLe32(z64, kSigZip64EocdLocator);
    appendLe32(z64, 0);
    appendLe64(z64, zip64EocdOffset);
    appendLe32(z64, 1);

    if (!writeBytes(z64)) {
      return false;
    }
  }

  QByteArray eocd;
  eocd.reserve(22);
  appendLe32(eocd, kSigEocd);
  appendLe16(eocd, 0); // number of this disk
  appendLe16(eocd, 0); // disk where central directory starts
  appendLe16(eocd, count >= kMaxUint16 ? kMaxUint16
                                       : static_cast<uint16_t>(count));
  appendLe16(eocd, count >= kMaxUint16 ? kMaxUint16
                                       : static_cast<uint16_t>(count));
  appendLe32(eocd, cdSize >= kMaxUint32 ? kMaxUint32
                                        : static_cast<uint32_t>(cdSize));
  appendLe32(eocd, cdOffset >= kMaxUint32 ? kMaxUint32
                                          : static_cast<uint32_t>(cdOffset));
  appendLe16(eocd, 0); // comment length

  if (!writeBytes(eocd)) {
    return false;
  }

  m_finished = true;
  return true;
}

bool ZipWriter::writeRaw(const char *data, qsizetype size) {
  qsizetype writtenTotal = 0;
  while (writtenTotal < size) {
    const qint64 written =
        m_device->write(data + writtenTotal, size - writtenTotal);
    if (written < 0) {
      m_error = m_device->errorString();
      return false;
    }
    writtenTotal += written;
  }
  m_offset += static_cast<uint64_t>(size);
  return true;
}

bool ZipWriter::writeBytes(const QByteArray &bytes) {
  return writeRaw(bytes.constData(), bytes.size());
}
