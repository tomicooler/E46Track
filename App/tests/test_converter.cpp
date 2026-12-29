#include <QtTest>

#include "converter.h"

class TestConverter : public QObject {
  Q_OBJECT

private slots:
  void brakeAndThrottleRanges() {
    Converter brake;
    brake.set(-0.07, 105.0, 0.0, 1.0);
    brake.doConvert(-0.07);
    QVERIFY(qAbs(brake.converted() - 0.0) < 1e-6);

    brake.doConvert(105.0);
    QVERIFY(qAbs(brake.converted() - 1.0) < 1e-6);

    brake.doConvert(52.465);
    QVERIFY(qAbs(brake.converted() - 0.5) < 1e-4);

    // Clamping outside input range
    brake.doConvert(-10.0);
    QCOMPARE(brake.converted(), 0.0);
    brake.doConvert(200.0);
    QCOMPARE(brake.converted(), 1.0);
  }

  void emitsSignalOnlyOnChange() {
    Converter conv;
    conv.set(0.75, 3.94, 0.0, 1.0);
    QSignalSpy spy(&conv, &Converter::convertedChanged);

    conv.doConvert(2.345);
    QCOMPARE(spy.count(), 1);
    QVERIFY(qAbs(conv.converted() - 0.5) < 1e-4);

    // Same value -> no duplicate signal
    conv.doConvert(2.345);
    QCOMPARE(spy.count(), 1);
  }

  void flatOutputRange() {
    Converter conv;
    conv.set(0.0, 10.0, 0.5, 0.5);
    conv.doConvert(5.0);
    QCOMPARE(conv.converted(), 0.5);
  }
};

QTEST_MAIN(TestConverter)
#include "test_converter.moc"
