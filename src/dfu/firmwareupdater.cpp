#include "firmwareupdater.h"
#include "dfutext.h"
#include <QFile>

std::unique_ptr<DfuTransport> FirmwareUpdater::open(const DfuDevice &dev)
{
    QString error;
    auto t = openDfu(dev, &error);
    if (!t)
        emit finished(false, dfuText("Cannot open {0}: {1}", {dev.label(), error}));
    else
        emit log(dfuText("Opened {0}", {dev.label()}));
    return t;
}

void FirmwareUpdater::write(const DfuDevice &dev, const QString &file, bool verify)
{
    FirmwareImage img;
    QString error;
    if (!readFirmware(file, &img, &error))
        return emit finished(false, dfuText("Cannot read {0}: {1}", {file, error}));
    for (const FirmwareSegment &s : img.segments)
        emit log(dfuText("Image: {0} bytes at 0x{1}",
                        {QString::number(s.data.size()), QString::number(s.address, 16).rightJustified(8, '0')}));
    auto t = open(dev);
    if (!t)
        return;
    DfuSe dfu(*t, [this](int p, const QString &step) { emit progress(p, step); });
    emit log(dfuText("Flash: {0} KB at 0x{1}",
                    {QString::number(dfu.flash().size() / 1024), QString::number(dfu.flash().base, 16).rightJustified(8, '0')}));
    if (!dfu.write(img, verify))
        return emit finished(false, dfuText("Upload failed: {0}", {dfu.error()}));
    emit finished(true, verify ? dfuText("Firmware written and verified") : dfuText("Firmware written"));
}

void FirmwareUpdater::read(const DfuDevice &dev, const QString &file)
{
    auto t = open(dev);
    if (!t)
        return;
    DfuSe dfu(*t, [this](int p, const QString &step) { emit progress(p, step); });
    QByteArray data;
    if (!dfu.readFlash(&data))
        return emit finished(false, dfuText("Reading the flash failed: {0}", {dfu.error()}));
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
        return emit finished(false, dfuText("Cannot write {0}: {1}", {file, f.errorString()}));
    emit finished(true, dfuText("Saved {0} KB of flash to {1}", {QString::number(data.size() / 1024), file}));
}

void FirmwareUpdater::leave(const DfuDevice &dev)
{
    auto t = open(dev);
    if (!t)
        return;
    DfuSe dfu(*t);
    if (!dfu.leave())
        return emit finished(false, dfuText("Leaving DFU failed: {0}", {dfu.error()}));
    emit finished(true, dfuText("The tinySA starts its firmware"));
}
