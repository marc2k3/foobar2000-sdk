#include "pfc-lite.h"
#include "audio_sample.h"
#include "primitives.h"
#include "byte_order.h"
#include <bit>
#include <cmath>

namespace pfc {
	float audio_math::decodeFloat24ptr(const void* sourcePtr) {
		PFC_STATIC_ASSERT(pfc::byte_order_is_little_endian);
		union {
			uint8_t bytes[4];
			float v;
		} u;
		const uint8_t* s = reinterpret_cast<const uint8_t*>(sourcePtr);
		u.bytes[0] = 0;
		u.bytes[1] = s[0];
		u.bytes[2] = s[1];
		u.bytes[3] = s[2];
		return u.v;
	}
	float audio_math::decodeFloat24ptrbs(const void* sourcePtr) {
		PFC_STATIC_ASSERT(pfc::byte_order_is_little_endian);
		union {
			uint8_t bytes[4];
			float v;
		} u;
		const uint8_t* s = reinterpret_cast<const uint8_t*>(sourcePtr);
		u.bytes[0] = 0;
		u.bytes[1] = s[2];
		u.bytes[2] = s[1];
		u.bytes[3] = s[0];
		return u.v;
	}

	// Decodes a small IEEE-754-style float (1 bit sign | exponentBits | fractionBits) to float32.
	// Every value of the supported source formats (float16, float8 E4M3) is exactly representable in float32.
	// Inf/NaN encodings (all-ones exponent) are deliberately decoded as large finite values, so corrupt or exotic data never yields Inf/NaN audio.
	template<typename source_t>
	static float decodeAnyFloat(source_t source, unsigned fractionBits, unsigned widthBits) {
		constexpr unsigned outFraction = 23;
		constexpr int outBias = 127;

		const unsigned exponentBits = widthBits - fractionBits - 1;
		PFC_ASSERT(fractionBits <= outFraction && exponentBits < 8);
		const int bias = (1 << (exponentBits - 1)) - 1;

		const uint32_t fraction = (uint32_t)source & ((1u << fractionBits) - 1);
		const unsigned exponent = ((unsigned)source >> fractionBits) & ((1u << exponentBits) - 1);
		const bool negative = (((unsigned)source >> (widthBits - 1)) & 1) != 0;

		float ret;
		if (exponent == 0) {
			// Zero (either sign) or subnormal: 0.fraction * 2^(1-bias)
			if (fraction == 0) return 0;
			ret = std::ldexp((float)fraction, 1 - bias - (int)fractionBits);
		} else {
			// Normal: 1.fraction * 2^(exponent-bias), rebuilt as float32 bits
			const uint32_t out = ((uint32_t)((int)exponent - bias + outBias) << outFraction) | (fraction << (outFraction - fractionBits));
			ret = std::bit_cast<float>(out);
		}
		return negative ? -ret : ret;
	}

	float audio_math::decodeFloat16(uint16_t source) {
		const unsigned fractionBits = 10;
		const unsigned widthBits = 16;
		return decodeAnyFloat(source, fractionBits, widthBits) / pfc::audio_math::float16scale;
	}

	float audio_math::decodeFloat8(uint8_t source) {
		const unsigned fractionBits = 3;
		const unsigned widthBits = 8;
		return decodeAnyFloat(source, fractionBits, widthBits) / pfc::audio_math::float8scale;
	}

	unsigned audio_math::bitrate_kbps(uint64_t fileSize, double duration) {
		if (fileSize > 0 && duration > 0) return (unsigned)floor((double)fileSize * 8 / (duration * 1000) + 0.5);
		return 0;
	}
}
