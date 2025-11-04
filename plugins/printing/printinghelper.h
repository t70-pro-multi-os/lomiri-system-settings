/*
 * Copyright (C) 2025 UBports Foundation
 *
 * Authors:
 *    Alfred Neumayer <dev.beidl@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3, as published
 * by the Free Software Foundation.
 *
 * This library is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include <QObject>

class PrintingHelper final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool useCupsSnap READ useCupsSnap)

public:
    explicit PrintingHelper(QObject *parent = nullptr);
    ~PrintingHelper() {};

    bool useCupsSnap();

private:
    bool m_useCupsSnap;
};
