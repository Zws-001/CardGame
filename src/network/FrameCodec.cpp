#include "FrameCodec.h"

#include <stdexcept>

std::string encodeFrame(std::string_view payload)
{
	if (payload.empty() || payload.size() > MaxFramePayloadSize) {
		throw std::length_error("Frame payload size is out of range");
	}

	const auto length = static_cast<std::uint32_t>(payload.size());

	// 大端序，最高有效字节放在最前面。
	const FrameHeader header{
		static_cast<std::uint8_t>((length >> 24) & 0xFFu),
		static_cast<std::uint8_t>((length >> 16) & 0xFFu),
		static_cast<std::uint8_t>((length >> 8) & 0xFFu),
		static_cast<std::uint8_t>(length & 0xFFu)
	};

	// 显式指定字节数，保留帧头和正文中可能出现的 '\0'。
	std::string frame(reinterpret_cast<const char*>(header.data()), header.size());
	frame.append(payload.data(), payload.size());

	return frame;


}


std::uint32_t decodeFrameLength(const FrameHeader& header)
{
	const std::uint32_t length =
		(static_cast<std::uint32_t>(header[0]) << 24) |
		(static_cast<std::uint32_t>(header[1]) << 16) |
		(static_cast<std::uint32_t>(header[2]) << 8) |
		static_cast<std::uint32_t>(header[3]);

	if (length == 0 || length > MaxFramePayloadSize) {
		throw std::length_error("Frame payload size is out of range");
	}

	return length;



}