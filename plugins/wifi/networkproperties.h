#ifndef NETWORKPROPERTIES_H
#define NETWORKPROPERTIES_H

#include <QObject>
#include <QString>

class NetworkPropertiesModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString ipAddress
            READ ipAddress
            WRITE setIpAddress
            NOTIFY ipAddressChanged)
    Q_PROPERTY(QString netmask
            READ netmask
            WRITE setNetmask
            NOTIFY netmaskChanged)
public:
    explicit NetworkPropertiesModel(QObject *parent = nullptr);
    ~NetworkPropertiesModel();
    const QString ipAddress() const;
    void setIpAddress(const QString &ipAddress);
    const QString netmask() const;
    void setNetmask(const QString &netmask);

Q_SIGNALS:
    void ipAddressChanged();
    void netmaskChanged();

private:
    QString m_ipAddress;
    QString m_netmask;
};

#endif // NETWORKPROPERTIES_H
