#include <QtTest>

#include "model.h"

class TestModel : public QObject {
  Q_OBJECT

private slots:
  void gettersSettersAndDeduplication() {
    Model model;
    QSignalSpy rpmSpy(&model, &Model::rpmChanged);
    QSignalSpy speedSpy(&model, &Model::speedChanged);
    QSignalSpy brakeSpy(&model, &Model::brakeChanged);

    model.setRpm(4200.0);
    QCOMPARE(model.rpm(), 4200.0);
    QCOMPARE(rpmSpy.count(), 1);

    // Same value should not re-emit
    model.setRpm(4200.0);
    QCOMPARE(rpmSpy.count(), 1);

    model.setSpeed(123.5);
    QCOMPARE(model.speed(), 123.5);
    QCOMPARE(speedSpy.count(), 1);

    model.setBrake(45.2);
    QCOMPARE(model.brake(), 45.2);
    QCOMPARE(brakeSpy.count(), 1);
  }

  void dataRoundTripTelemetryFields() {
    Model model;
    Model::Data d;
    d.timestamp = 1700000000000LL;
    d.speed = 88.0;
    d.brake = 12.5;
    d.steeringAngle = -35.0;
    d.throttle = 2.5;
    d.rpm = 5500.0;
    d.yaw = 14.2;
    d.latg = 0.72;

    model.setData(d);
    const Model::Data out = model.data();
    QCOMPARE(out.timestamp, d.timestamp);
    QCOMPARE(out.speed, d.speed);
    QCOMPARE(out.brake, d.brake);
    QCOMPARE(out.steeringAngle, d.steeringAngle);
    QCOMPARE(out.throttle, d.throttle);
    QCOMPARE(out.rpm, d.rpm);
    QCOMPARE(out.yaw, d.yaw);
    QCOMPARE(out.latg, d.latg);
  }
};

QTEST_MAIN(TestModel)
#include "test_model.moc"
