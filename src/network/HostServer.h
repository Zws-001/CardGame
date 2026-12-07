#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

#include <asio.hpp>

#include "TcpSession.h"

class HostServer : public std::enable_shared_from_this<HostServer>
{
public:
	using SessionId = std::uint64_t;
	using ConnectHandler = std::function<void(SessionId)>;
	using MessageHandler = std::function<void(SessionId, std::string)>;
	using DisconnectHandler = std::function<void(SessionId, asio::error_code)>;

	HostServer(asio::io_context& io,
		ConnectHandler onConnect,
		MessageHandler onMessage,
		DisconnectHandler onDisconnect);

	// 绑定并开始监听，返回实际监听地址和端口。
	asio::ip::tcp::endpoint listen(const asio::ip::tcp::endpoint& endpoint);

	// 将正文交给指定的 TcpSession 封帧并发送。
	void sendTo(SessionId id, std::string payload);

	// 停止接受连接，并请求现有会话关闭。
	void stop();
    void closePeer(SessionId id, bool drainWrites);

private:
	void acceptNext();
	void addSession(asio::ip::tcp::socket socket);

	asio::ip::tcp::acceptor acceptor_;
	std::unordered_map<SessionId, std::shared_ptr<TcpSession>> sessions_;
	SessionId nextSessionId_ = 1;
	bool stopping_ = false;

	ConnectHandler onConnect_;
	MessageHandler onMessage_;
	DisconnectHandler onDisconnect_;
};