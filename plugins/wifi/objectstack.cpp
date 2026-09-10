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

#include "objectstack.h"

ObjectStack::ObjectStack(QObject *parent):
    QObject(parent)
{
}

ObjectStack::~ObjectStack()
{
}

QObject *ObjectStack::head() const
{
    return !m_objects.isEmpty() ? m_objects.first() : nullptr;
}

void ObjectStack::setHead(QObject *object)
{
    if (head() != object) {
        m_objects.clear();
        push(object);
        Q_EMIT headChanged(object);
    }
}

QObject *ObjectStack::tail() const
{
    return !m_objects.isEmpty() ? m_objects.last() : nullptr;
}

void ObjectStack::push(QObject *object)
{
    m_objects << object;
    Q_EMIT tailChanged(object);
}

QObject *ObjectStack::pop()
{
    if (m_objects.isEmpty()) {
        return nullptr;
    }
    QObject *object = m_objects.takeLast();

    Q_EMIT tailChanged(tail());
    if (m_objects.isEmpty()) {
        Q_EMIT headChanged(nullptr);
    }

    return object;
}
