/*
 * tristarxs_hash.hpp
 *
 * Copyright 2025 Alexander Kart
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 3 as published
 * by the Free Software Foundation. You should have received a copy of the
 * GNU General Public License along with this program. If not, see
 * < https://www.gnu.org/licenses/gpl-3.0.txt >
 *
 * This program is distributed without any warranty.
 */

#ifndef TRISTARXS_HASH_HPP
#define TRISTARXS_HASH_HPP

#include <stdint.h>
#include <QByteArray>
#include <QFile>

typedef QPair<quint64, quint64> Hash128;
typedef quint64 Hash64;

uint64_t tristarxs_hash_64(const uint8_t *data, uint64_t len);
std::pair<uint64_t, uint64_t> tristarxs_hash_128(const uint8_t *data, uint64_t len);

Hash64 tristarxs_hash_64(const QByteArray &data);
Hash128 tristarxs_hash_128(const QByteArray &data);
Hash128 tristarxs_hash_128(QFile &file);

#endif // TRISTARXS_HASH_HPP
