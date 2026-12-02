/*
 * Copyright (C) 2022 Guido Berhoerster <guido+ubports@berhoerster.name>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSysInfo>
#include <fstream>
#include <memory>
#include <sstream>
#include <unistd.h>

#ifdef ENABLE_DEVICEINFO
#include <deviceinfo.h>
#endif

#include "systeminfo.h"
#include "storageabout.h"

SystemInfo::SystemInfo(QObject *parent) : QObject(parent)
{
}

SystemInfo::~SystemInfo()
{
}

QString SystemInfo::buildAbi()
{
    return QSysInfo::buildAbi();
}

QString SystemInfo::cpuArch()
{
    return QSysInfo::currentCpuArchitecture();
}

QString SystemInfo::kernelVersion()
{
    return QSysInfo::kernelVersion();
}

static std::string dmi_devicename()
{
    std::string str1;
    std::string str2;
    std::ifstream dmi_vendor("/sys/devices/virtual/dmi/id/sys_vendor");
    std::ifstream dmi_model("/sys/devices/virtual/dmi/id/product_name");

    std::getline(dmi_vendor, str1);
    std::getline(dmi_model, str2);
    return str1 + " " + str2;
}

static std::string devicetree_devicename()
{
    std::string str;
    std::ifstream devicetree_model("/proc/device-tree/model");

    std::getline(devicetree_model, str);
    return str;
}

QString SystemInfo::prettyName()
{
    QString str = "unknown";
    auto storageAbout = std::make_unique<StorageAbout>();
#ifdef ENABLE_DEVICEINFO
    DeviceInfo info;
    str = QString::fromStdString(info.prettyName());
#endif
    if (str.toStdString() == "unknown"
        || str.toStdString() == "Generic device"
        || str.toStdString() == "Generic Halium device"
        || str.toStdString() == "Generic linux device") {
    // Fallback if we happen to stumble onto default values.
        if (!storageAbout->vendorString().isEmpty()) {
            return storageAbout->vendorString();
        } else if (access("/sys/devices/virtual/dmi", F_OK) != -1) {
            return QString::fromStdString(dmi_devicename());
        } else {
            return QString::fromStdString(devicetree_devicename());
        }
    }
    return str;
}

// The GPU as its kernel driver names it. Mali GPUs on Android kernels use
// ARM's kbase driver, which is not a DRM driver, so tools that look in
// /sys/class/drm can find only the display controller in that mode. kbase reports the GPU in
// its gpuinfo attribute ("Mali-G57 2 cores r0p1 0x90930010"), shown as ARM
// names the configuration ("Mali-G57 MC2"). Adreno: KGSL's gpu_model.
static QString firstLine(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readLine()).trimmed();
}

QString SystemInfo::gpuName()
{
    const QString mali = firstLine(QStringLiteral("/sys/class/misc/mali0/device/gpuinfo"));
    if (!mali.isEmpty()) {
        static const QRegularExpression cores(QStringLiteral("^(\\S+)\\s+(\\d+)\\s+cores?\\b"));
        const QRegularExpressionMatch match = cores.match(mali);
        if (match.hasMatch())
            return QStringLiteral("%1 MC%2").arg(match.captured(1), match.captured(2));
        return mali.section(QLatin1Char(' '), 0, 0);
    }
    const QString adreno = firstLine(QStringLiteral("/sys/class/kgsl/kgsl-3d0/gpu_model"));
    if (!adreno.isEmpty())
        return adreno;

    const QDir drm(QStringLiteral("/sys/class/drm"));
    for (const QString &node : drm.entryList({QStringLiteral("renderD*")}, QDir::Dirs)) {
        const QString device = drm.filePath(node + QStringLiteral("/device"));
        const QFileInfo driver(device + QStringLiteral("/driver"));
        if (QFileInfo(driver.symLinkTarget()).fileName() != QStringLiteral("panfrost"))
            continue;

        QFile compatible(device + QStringLiteral("/of_node/compatible"));
        if (compatible.open(QIODevice::ReadOnly) &&
            compatible.readAll().split('\0').contains(QByteArrayLiteral("mediatek,mt6789-mali")))
            return QStringLiteral("Mali-G57 (Panfrost)");
    }
    return QString();
}

bool SystemInfo::supportsRebootToRecovery()
{
#ifdef ENABLE_DEVICEINFO
    DeviceInfo info;
    return info.get("supportsRebootToRecovery", "false") == "true";
#else
    return false;
#endif
}
