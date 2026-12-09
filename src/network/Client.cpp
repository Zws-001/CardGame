#include "Client.h"

#include <stdexcept>
#include <utility>

Client::Client(asio::io_context& io,
	ConnectHandler onConnect,
	MessageHandler onMessage,
	DisconnectHandler onDisconnect)
	: executor_(io.get_executor()),
	onConnect_(std::move(onConnect)),
	onMessage_(std::move(onMessage)),
	onDisconnect_(std::move(onDisconnect))
{
}

void Client::connect(const asio::ip::tcp::endpoint& endpoint)
{
	auto self = shared_from_this();

	asio::post(executor_, [self, endpoint] {
		if (self->connectingSocket_ || self->session_) {
			return;
		}

		auto socket = std::make_shared<asio::ip::tcp::socket>(self->executor_);
		self->connectingSocket_ = socket;

		socket->async_connect(endpoint,
			[self, socket](const asio::error_code& error) {
				self->handleConnect(socket, error);
			});
		});
}

void Client::send(std::string payload)
{
	if (payload.empty() || payload.size() > MaxFramePayloadSize) {
		throw std::length_error("Frame payload size is out of range");
	}

	auto self = shared_from_this();

	asio::post(executor_, [self, payload = std::move(payload)]() mutable {
		if (self->session_) {
			self->session_->enqueueWrite(std::move(payload));
		}
		});
}

void Client::disconnect()
{
	auto self = shared_from_this();

	asio::post(executor_, [self] {
		if (self->connectingSocket_) {
			// 移出当前 socket，让迟到的连接回调识别出这次尝试已取消。
			auto socket = std::move(self->connectingSocket_);
			asio::error_code ignored;
			socket->close(ignored);

			if (self->onConnect_) {
				self->onConnect_(asio::error::operation_aborted);
			}
			return;
		}

		if (self->session_) {
			self->session_->close();
		}
		});
}

void Client::handleConnect(
	const std::shared_ptr<asio::ip::tcp::socket>& socket,
	asio::error_code error)
{
	if (connectingSocket_ != socket) {
		return;
	}

	connectingSocket_.reset();

	if (error) {
		if (onConnect_) {
			onConnect_(error);
		}
		return;
	}

	const std::weak_ptr<Client> weakClient = weak_from_this();

	session_ = std::make_shared<TcpSession>(
		std::move(*socket),
		[weakClient](std::string payload) {
			if (auto client = weakClient.lock()) {
				if (client->onMessage_) {
					client->onMessage_(std::move(payload));
				}
			}
		},
		[weakClient](asio::error_code reason) {
			if (auto client = weakClient.lock()) {
				client->session_.reset();

				if (client->onDisconnect_) {
					client->onDisconnect_(reason);
				}
			}
		});

	session_->start();

	if (onConnect_) {
		onConnect_(asio::error_code{});
	}
}