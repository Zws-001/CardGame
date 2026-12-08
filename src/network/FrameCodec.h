#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

inline constexpr std::size_t FrameHeaderSize = 4;
inline constexpr std::uint32_t MaxFramePayloadSize = 262144;

using FrameHeader = std::array<std::uint8_t, FrameHeaderSize>;

// 返回完整帧，由 4 字节大端长度头和正文组成。
// 正文长度超出 [1, MaxFramePayloadSize] 时抛出 std::length_error。
std::string encodeFrame(std::string_view payload);

// 从已经读满的 4 字节帧头解出正文长度，单位为字节。
// 正文长度超出 [1, MaxFramePayloadSize] 时抛出 std::length_error。
std::uint32_t decodeFrameLength(const FrameHeader& header);