#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>

#include <asio.hpp>

#include "FrameCodec.h"

class TcpSession : public std::enable_shared_from_this<TcpSession>
{
public:
	using MessageHandler = std::function<void(std::string)>;
	using CloseHandler = std::function<void(asio::error_code)>;

	TcpSession(asio::ip::tcp::socket socket,
		MessageHandler onMessage,
		CloseHandler onClose);

	void start();
	void enqueueWrite(std::string payload);
	void close();
    void closeAfterWrites();

private:
	void readHeader();
	void readBody(std::uint32_t length);
	void writeNext();
    void finishWrites();
	void closeImpl(asio::error_code reason);

	asio::ip::tcp::socket socket_;
	FrameHeader readHeaderBuffer_{};
	std::string readBodyBuffer_;
	std::deque<std::string> writeQueue_;

	MessageHandler onMessage_;
	CloseHandler onClose_;

	bool started_ = false;
	bool closed_ = false;
    bool draining_ = false;
    asio::steady_timer drainTimer_{socket_.get_executor()};
};