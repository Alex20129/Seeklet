/*
 * tristarxs_hash.cpp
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

#include "tristarxs_hash.hpp"

static constexpr uint64_t TRISTARXS64_K1=0x7AD30A72C594E311;
static constexpr uint64_t TRISTARXS64_K2=0x5AD30A72C594E307;
static constexpr uint64_t TRISTARXS64_K3=0x3AD30A72C594E31B;

static constexpr uint64_t INITIAL_OFFSET_A=0x7A643C25D6EDAB31;
static constexpr uint64_t INITIAL_OFFSET_B=0x5B210293948B3913;

static inline void tristarxs_64_proc(uint64_t &val)
{
	val^=val>>31;
	val*=TRISTARXS64_K1;
	val^=val<<9;
	val*=TRISTARXS64_K2;
	val^=val>>29;
	val*=TRISTARXS64_K3;
}

static inline void tristarxs_64_round(uint64_t &a, const uint8_t *data, uint64_t len)
{
	for(uint64_t i=0; i<len; i++)
	{
		a+=data[i];
		tristarxs_64_proc(a);
	}
}

static inline void tristarxs_128_round(uint64_t &a, uint64_t &b, const uint8_t *data, uint64_t len)
{
	for(uint64_t i=0; i<len; i++)
	{
		a+=data[i];
		b+=data[i];
		uint64_t mix=a^b;
		tristarxs_64_proc(a);
		tristarxs_64_proc(b);
		a^=mix;
		b^=mix;
	}
}

uint64_t tristarxs_hash_64(const uint8_t *data, uint64_t len)
{
	uint64_t result=INITIAL_OFFSET_A+len;
	tristarxs_64_round(result, data, len);
	return result;
}

std::pair<uint64_t, uint64_t> tristarxs_hash_128(const uint8_t *data, uint64_t len)
{
	uint64_t result_l=INITIAL_OFFSET_A+len;
	uint64_t result_h=INITIAL_OFFSET_B+len;
	tristarxs_128_round(result_l, result_h, data, len);
	return {result_l, result_h};
}

static Hash128 hashOpenFile(QFile &file)
{
	static constexpr qint64 headerSize=32;
	static constexpr uint64_t alignment=8;
	static constexpr uint8_t padding[2+alignment-1]={0xff, 0x00};
	if(!file.isReadable() || file.isSequential())
	{
		return {};
	}
	const qint64 fileSize=file.size();
	if(fileSize<headerSize)
	{
		return {};
	}
	qint64 remaining=fileSize-headerSize;
	const uint64_t bodySize=static_cast<uint64_t>(remaining);
	const uint64_t zeroFill=(alignment-(bodySize+2)%alignment)%alignment;
	const uint64_t paddingSize=2+zeroFill;
	const uint64_t paddedSize=bodySize+paddingSize;
	uint64_t result_a=INITIAL_OFFSET_A+paddedSize;
	uint64_t result_b=INITIAL_OFFSET_B+paddedSize;
	char buffer[64*1024];
	for(;;)
	{
		const qint64 count=file.read(buffer, sizeof(buffer));
		if(count<0 || count>remaining)
		{
			return {};
		}
		if(count==0)
		{
			if(remaining!=0 || file.error()!=QFileDevice::NoError)
			{
				return {};
			}
			break;
		}
		tristarxs_128_round(result_a, result_b, reinterpret_cast<const uint8_t *>(buffer), count);
		remaining-=count;
	}
	tristarxs_128_round(result_a, result_b, padding, paddingSize);
	return {result_a, result_b};
}

Hash64 tristarxs_hash_64(const QByteArray &data)
{
	return tristarxs_hash_64(reinterpret_cast<const uint8_t*>(data.constData()), data.size());
}

Hash128 tristarxs_hash_128(const QByteArray &data)
{
	return tristarxs_hash_128(reinterpret_cast<const uint8_t*>(data.constData()), data.size());
}

Hash128 tristarxs_hash_128(QFile &file)
{
	Hash128 result(0,0);
	if(!file.isOpen())
	{
		return result;
	}
	const bool textMode=file.isTextModeEnabled();
	file.setTextModeEnabled(false);
	result=hashOpenFile(file);
	file.setTextModeEnabled(textMode);
	return result;
}
