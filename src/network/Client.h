#pragma once

#include <functional>
#include <memory>
#include <string>

#include <asio.hpp>

#include "TcpSession.h"

class Client : public std::enable_shared_from_this<Client>
{
public:
	using ConnectHandler = std::function<void(asio::error_code)>;
	using MessageHandler = TcpSession::MessageHandler;
	using DisconnectHandler = TcpSession::CloseHandler;

	Client(asio::io_context& io,
		ConnectHandler onConnect,
		MessageHandler onMessage,
		DisconnectHandler onDisconnect);

	// 异步连接房主，连接结果通过 onConnect 通知。
	void connect(const asio::ip::tcp::endpoint& endpoint);

	// 将正文交给当前 TcpSession 封帧并发送。
	void send(std::string payload);

	// 取消正在进行的连接，或关闭已建立的会话。
	void disconnect();

private:
	void handleConnect(
		const std::shared_ptr<asio::ip::tcp::socket>& socket,
		asio::error_code error);

	asio::io_context::executor_type executor_;
	std::shared_ptr<asio::ip::tcp::socket> connectingSocket_;
	std::shared_ptr<TcpSession> session_;

	ConnectHandler onConnect_;
	MessageHandler onMessage_;
	DisconnectHandler onDisconnect_;
};