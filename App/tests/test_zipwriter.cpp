#include <QBuffer>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include "zipwriter.h"

class TestZipWriter : public QObject {
  Q_OBJECT

private slots:
  void computesStandardCrc32() {
    // IEEE 802.3 CRC-32 check value for "123456789" is 0xCBF43926
    const QByteArray sample("123456789");
    QCOMPARE(ZipWriter::crc32(sample.constData(), sample.size()),
             uint32_t{0xCBF43926u});
    QCOMPARE(ZipWriter::crc32("", 0), uint32_t{0u});
  }

  void writesValidUncompressedZipAndZip64() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    const QByteArray pngPayload("\x89PNG\r\n\x1a\nfake-png-bytes", 22);
    const QByteArray txtPayload("file '0000000000.png'\nduration 0.017\n");
    const QByteArray shPayload(
        "#!/bin/bash\nffmpeg -f concat -i input.txt output.mp4\n");

    for (bool forceZip64 : {false, true}) {
      const QString zipPath = tempDir.filePath(
          forceZip64 ? QStringLiteral("test64.zip")
                     : QStringLiteral("test32.zip"));
      QFile out(zipPath);
      QVERIFY(out.open(QFile::WriteOnly));

      ZipWriter writer(&out);
      writer.setForceZip64(forceZip64);
      QVERIFY(writer.addFile(QStringLiteral("0000000000.png"), pngPayload));
      QVERIFY(writer.addFile(QStringLiteral("input.txt"), txtPayload));
      QVERIFY(writer.addFile(QStringLiteral("ffmpeg.sh"), shPayload,
                             ZipWriter::kExecutableFileMode));
      QVERIFY(writer.finish());
      QCOMPARE(writer.entryCount(), 3);
      out.close();

      // Verify archive structure, CRCs, STORE method (0), contents, and
      // executable permission on ffmpeg.sh using Python's stdlib zipfile.
      QProcess py;
      py.start(QStringLiteral("python3"),
               {QStringLiteral("-c"),
                QStringLiteral(
                    "import sys, zipfile\n"
                    "with zipfile.ZipFile(sys.argv[1], 'r') as z:\n"
                    "    assert z.testzip() is None\n"
                    "    names = z.namelist()\n"
                    "    assert names == ['0000000000.png', 'input.txt', "
                    "'ffmpeg.sh'], names\n"
                    "    for info in z.infolist():\n"
                    "        assert info.compress_type == zipfile.ZIP_STORED\n"
                    "    sh_mode = (z.getinfo('ffmpeg.sh').external_attr >> "
                    "16) & 0o777\n"
                    "    assert sh_mode == 0o755, oct(sh_mode)\n"
                    "    assert z.read('input.txt').startswith(b\"file "
                    "'0000000000.png'\")\n"
                    "    assert z.read('ffmpeg.sh').startswith(b'#!/bin/bash')\n"
                    "    assert z.read('0000000000.png').startswith(b'\\x89PNG')"
                    "\n"),
                zipPath});
      QVERIFY(py.waitForFinished(5000));
      QCOMPARE(py.exitStatus(), QProcess::NormalExit);
      QCOMPARE(py.exitCode(), 0);
    }
  }

  void rejectsWritesAfterFinish() {
    QBuffer buffer;
    QVERIFY(buffer.open(QIODevice::WriteOnly));

    ZipWriter writer(&buffer);
    QVERIFY(writer.addFile(QStringLiteral("a.txt"), QByteArray("hello")));
    QVERIFY(writer.finish());
    QVERIFY(!writer.addFile(QStringLiteral("b.txt"), QByteArray("world")));
    QVERIFY(!writer.errorString().isEmpty());
  }
};

QTEST_MAIN(TestZipWriter)
#include "test_zipwriter.moc"
