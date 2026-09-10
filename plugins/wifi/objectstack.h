/*
 * Copyright 2013 Canonical Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 3.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors:
 *      Nick Dedekind <nick.dedekind@canonical.com>
 */

#ifndef OBJECTSTACK_H
#define OBJECTSTACK_H

#include <QObject>
#include <QList>
#include <QtQml/qqml.h>

class ObjectStack: public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QObject *head READ head WRITE setHead NOTIFY headChanged)
    Q_PROPERTY(QObject *tail READ tail NOTIFY tailChanged)

public:
    explicit ObjectStack(QObject *parent = 0);
    ~ObjectStack();

    QObject *head() const;
    void setHead(QObject *object);

    QObject *tail() const;

    Q_INVOKABLE void push(QObject *object);
    Q_INVOKABLE QObject *pop();

Q_SIGNALS:
    void headChanged(QObject *head);
    void tailChanged(QObject *tail);

private:
    QList<QObject*> m_objects;
};

#endif // OBJECTSTACK_H
