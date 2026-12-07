#include "HostServer.h"

#include <stdexcept>
#include <utility>

HostServer::HostServer(asio::io_context& io,
	ConnectHandler onConnect,
	MessageHandler onMessage,
	DisconnectHandler onDisconnect)
	: acceptor_(io),
	onConnect_(std::move(onConnect)),
	onMessage_(std::move(onMessage)),
	onDisconnect_(std::move(onDisconnect))
{
}

asio::ip::tcp::endpoint HostServer::listen(
	const asio::ip::tcp::endpoint& endpoint)
{
	if (stopping_ || acceptor_.is_open()) {
		throw std::logic_error("HostServer cannot start listening in this state");
	}

	// 先完成绑定。失败时由局部监听器自动释放资源。
	asio::ip::tcp::acceptor listener(acceptor_.get_executor());
	listener.open(endpoint.protocol());
	listener.bind(endpoint);
	listener.listen();

	const auto boundEndpoint = listener.local_endpoint();
	acceptor_ = std::move(listener);

	acceptNext();
	return boundEndpoint;
}

void HostServer::sendTo(SessionId id, std::string payload)
{
	// 在调用线程报告非法长度，避免封帧异常从 I/O 回调传出。
	if (payload.empty() || payload.size() > MaxFramePayloadSize) {
		throw std::length_error("Frame payload size is out of range");
	}

	auto self = shared_from_this();

	asio::post(acceptor_.get_executor(),
		[self, id, payload = std::move(payload)]() mutable {
			if (self->stopping_) {
				return;
			}

			const auto session = self->sessions_.find(id);
			if (session != self->sessions_.end()) {
				session->second->enqueueWrite(std::move(payload));
			}
		});
}

void HostServer::stop()
{
	auto self = shared_from_this();

	asio::post(acceptor_.get_executor(), [self] {
		if (self->stopping_) {
			return;
		}

		self->stopping_ = true;

		asio::error_code ignored;
		self->acceptor_.close(ignored);

		// TcpSession::close() 会投递关闭操作。
		// 会话稍后在各自的关闭回调中从连接表移除。
		for (const auto& entry : self->sessions_) {
			entry.second->closeAfterWrites();
		}
		});
}

void HostServer::acceptNext()
{
	auto self = shared_from_this();

	acceptor_.async_accept(
		[self](const asio::error_code& error, asio::ip::tcp::socket socket) {
			if (self->stopping_ || error == asio::error::operation_aborted) {
				return;
			}

			if (error == asio::error::connection_aborted) {
				self->acceptNext();
				return;
			}

			if (error) {
				self->stop();
				return;
			}

			self->addSession(std::move(socket));
			self->acceptNext();
		});
}

void HostServer::addSession(asio::ip::tcp::socket socket)
{
	const SessionId id = nextSessionId_++;
	const std::weak_ptr<HostServer> weakServer = weak_from_this();

	auto session = std::make_shared<TcpSession>(
		std::move(socket),
		[weakServer, id](std::string payload) {
			if (auto server = weakServer.lock()) {
				if (server->onMessage_) {
					server->onMessage_(id, std::move(payload));
				}
			}
		},
		[weakServer, id](asio::error_code error) {
			if (auto server = weakServer.lock()) {
				server->sessions_.erase(id);
				if (server->onDisconnect_) {
					server->onDisconnect_(id, error);
				}
			}
		});

	sessions_.emplace(id, session);
	session->start();

	if (onConnect_) {
		onConnect_(id);
	}
}

void HostServer::closePeer(SessionId id, bool drainWrites)
{
    auto self = shared_from_this();
    asio::post(acceptor_.get_executor(), [self, id, drainWrites] {
        const auto it = self->sessions_.find(id);
        if (it == self->sessions_.end()) {
            return;
        }
        if (drainWrites) {
            it->second->closeAfterWrites();
        } else {
            it->second->close();
        }
    });
}
