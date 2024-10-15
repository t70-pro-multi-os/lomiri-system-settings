#include "networkproperties.h"

NetworkPropertiesModel::NetworkPropertiesModel(QObject *parent)
    : QObject(parent), m_ipAddress(""), m_netmask("")
{
}

NetworkPropertiesModel::~NetworkPropertiesModel()
{
}


const QString NetworkPropertiesModel::ipAddress() const
{
    return m_ipAddress;
}

void NetworkPropertiesModel::setIpAddress(const QString &ipAddress)
{
    if (m_ipAddress != ipAddress) {
        m_ipAddress = ipAddress;
        emit ipAddressChanged();
    }
}

const QString NetworkPropertiesModel::netmask() const
{
    return m_netmask;
}

void NetworkPropertiesModel::setNetmask(const QString &netmask)
{
    if (m_netmask != netmask) {
        m_netmask = netmask;
        emit netmaskChanged();
    }
}
