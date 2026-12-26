#include "firmwaredialog.h"
#include "ui_firmwaredialog.h"
#include "dfutext.h"
#include "i18n.h"
#include <QDateTime>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>

FirmwareDialog::FirmwareDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::FirmwareDialog), m_worker(new FirmwareUpdater)
{
    ui->setupUi(this);
    qRegisterMetaType<DfuDevice>();
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.start();

    // the DFU library knows nothing about the UI language: hand it i18n's translator
    setDfuTextTranslator([](const QString &en, const QStringList &args) { return trArgs(en, args); });

    connect(m_worker, &FirmwareUpdater::progress, this, [this](int p, const QString &step) {
        ui->dfuProgress->setValue(p);
        ui->dfuProgress->setFormat(trx(step) + " %p%");
    });
    connect(m_worker, &FirmwareUpdater::log, this, &FirmwareDialog::log);
    connect(m_worker, &FirmwareUpdater::finished, this, [this](bool ok, const QString &message) {
        log((ok ? "" : "ERROR: ") + trx(message));
        const bool left = ok && m_op == Op::Leave;
        m_op = Op::None;
        setBusy(false);
        refresh();
        if (left)
            emit dfuLeft();  // the unit reboots into its firmware; let the main window reconnect
    });

    connect(ui->enterDfuButton, &QPushButton::clicked, this, [this] {
        log(trx("Sending 'reset dfu' to the connected tinySA"));
        emit enterDfuRequested();
        m_dfuSeen = false;  // the warning below only makes sense when no device ever showed up
        QTimer::singleShot(10000, this, [this] {  // older tinySA Ultra firmware only restarts
            refresh();
            if (m_devices.isEmpty() && !m_dfuSeen)
                log(trx("No tinySA in DFU mode appeared. Older tinySA Ultra firmware restarts normally "
                        "on 'reset dfu': switch it off, hold the jog switch pressed and switch it on."));
        });
    });
    connect(ui->browseFirmwareButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, trx("Firmware file"), ui->firmwareEdit->text(),
                                                          trx("Firmware (*.bin *.hex *.dfu);;All files (*)"));
        if (!path.isEmpty())
            ui->firmwareEdit->setText(path);
    });
    connect(ui->uploadButton, &QPushButton::clicked, this, [this] {
        const DfuDevice *d = device();
        const QString file = ui->firmwareEdit->text();
        if (!d || !QFileInfo::exists(file)) {
            log(trx("Choose a DFU device and an existing firmware file first"));
            return;
        }
        if (QMessageBox::question(this, trx("Firmware update"),
                                  trArgs("Write {0} to the tinySA?", {QFileInfo(file).fileName()}))
            == QMessageBox::Yes)
            startWrite(file, ui->verifyCheck->isChecked());
    });
    connect(ui->saveFlashButton, &QPushButton::clicked, this, [this] {
        const DfuDevice *d = device();
        if (!d)
            return;
        const QString file = QFileDialog::getSaveFileName(
            this, "Save flash", "tinySA flash " + QDateTime::currentDateTime().toString("yyyy-MM-dd hh-mm") + ".bin",
            "Binary (*.bin)");
        if (!file.isEmpty())
            startRead(file);
    });
    connect(ui->leaveDfuButton, &QPushButton::clicked, this, &FirmwareDialog::startLeave);
    connect(&m_poll, &QTimer::timeout, this, &FirmwareDialog::refresh);
    setBusy(false);
}

FirmwareDialog::~FirmwareDialog()
{
    m_thread.quit();
    m_thread.wait();
}

bool FirmwareDialog::startWrite(const QString &file, bool verify)
{
    const DfuDevice *d = device();
    if (!d || m_busy)
        return false;
    setBusy(true);
    m_op = Op::Write;
    QMetaObject::invokeMethod(m_worker, [w = m_worker, dev = *d, file, verify] { w->write(dev, file, verify); });
    return true;
}

bool FirmwareDialog::startRead(const QString &file)
{
    const DfuDevice *d = device();
    if (!d || m_busy)
        return false;
    setBusy(true);
    m_op = Op::Read;
    QMetaObject::invokeMethod(m_worker, [w = m_worker, dev = *d, file] { w->read(dev, file); });
    return true;
}

bool FirmwareDialog::startLeave()
{
    const DfuDevice *d = device();
    if (!d || m_busy)
        return false;
    setBusy(true);
    m_op = Op::Leave;
    QMetaObject::invokeMethod(m_worker, [w = m_worker, dev = *d] { w->leave(dev); });
    return true;
}

void FirmwareDialog::showEvent(QShowEvent *e)
{
    refresh();
    m_poll.start(1000);  // DFU devices come and go when the tinySA restarts
    QDialog::showEvent(e);
}

void FirmwareDialog::hideEvent(QHideEvent *e)
{
    m_poll.stop();
    QDialog::hideEvent(e);
}

void FirmwareDialog::setConnected(bool connected)
{
    m_canEnterDfu = connected;
    setBusy(m_busy);
}

QString FirmwareDialog::logText() const
{
    return ui->dfuLog->toPlainText();
}

void FirmwareDialog::log(const QString &line)
{
    ui->dfuLog->appendPlainText(QTime::currentTime().toString("hh:mm:ss ") + line);
}

const DfuDevice *FirmwareDialog::device() const
{
    const int i = ui->dfuDeviceCombo->currentIndex();
    return i >= 0 && i < m_devices.size() ? &m_devices[i] : nullptr;
}

void FirmwareDialog::refresh()
{
    if (m_busy)
        return;
    const QList<DfuDevice> found = findDfuDevices();
    QStringList was, now;
    for (const DfuDevice &d : m_devices)
        was << d.instanceId + d.service;
    for (const DfuDevice &d : found)
        now << d.instanceId + d.service;
    if (was == now)
        return;
    m_devices = found;
    if (!m_devices.isEmpty())
        m_dfuSeen = true;
    ui->dfuDeviceCombo->clear();
    for (const DfuDevice &d : m_devices) {
        ui->dfuDeviceCombo->addItem(d.label());
        log(trArgs("Found {0}", {d.label()}));
    }
    retranslateWidgets(ui->dfuDeviceCombo);
    if (!m_devices.isEmpty())  // with a placeholder text Qt does not select the first item
        ui->dfuDeviceCombo->setCurrentIndex(0);
    setBusy(false);
}

void FirmwareDialog::setBusy(bool busy)
{
    m_busy = busy;
    const bool dev = !busy && !m_devices.isEmpty();
    ui->uploadButton->setEnabled(dev);
    ui->saveFlashButton->setEnabled(dev);
    ui->leaveDfuButton->setEnabled(dev);
    ui->dfuDeviceCombo->setEnabled(!busy);
    ui->enterDfuButton->setEnabled(!busy && m_canEnterDfu);
    if (!busy)
        ui->dfuProgress->setFormat("%p%");
}
