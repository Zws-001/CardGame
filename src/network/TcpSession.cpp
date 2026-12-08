#include "TcpSession.h"

#include <cstddef>
#include <stdexcept>
#include <utility>

TcpSession::TcpSession(asio::ip::tcp::socket socket,
	MessageHandler onMessage,
	CloseHandler onClose)
	: socket_(std::move(socket)),
	onMessage_(std::move(onMessage)),
	onClose_(std::move(onClose))
{
}

void TcpSession::start()
{
	auto self = shared_from_this();

	asio::post(socket_.get_executor(), [self] {
		if (self->started_ || self->closed_) {
			return;
		}

		self->started_ = true;
		self->readHeader();
		});
}

void TcpSession::enqueueWrite(std::string payload)
{
	// 在调用线程封帧。正文长度非法时，由调用方收到 length_error。
	auto frame = encodeFrame(payload);
	auto self = shared_from_this();

	asio::post(socket_.get_executor(),
		[self, frame = std::move(frame)]() mutable {
			if (self->closed_ || self->draining_) {
				return;
			}

            if (self->writeQueue_.size() >= 64) {
                self->closeImpl(asio::error::no_buffer_space);
                return;
            }
			const bool wasEmpty = self->writeQueue_.empty();
			self->writeQueue_.push_back(std::move(frame));

			if (wasEmpty) {
				self->writeNext();
			}
		});
}

void TcpSession::close()
{
	auto self = shared_from_this();

	asio::post(socket_.get_executor(), [self] {
		self->closeImpl(asio::error::operation_aborted);
		});
}

void TcpSession::readHeader()
{
	auto self = shared_from_this();

	asio::async_read(socket_, asio::buffer(readHeaderBuffer_),
		[self](const asio::error_code& error, std::size_t) {
			if (self->closed_) {
				return;
			}
			if (error) {
				self->closeImpl(error);
				return;
			}

			std::uint32_t length;
			try {
				length = decodeFrameLength(self->readHeaderBuffer_);
			}
			catch (const std::length_error&) {
				self->closeImpl(asio::error::message_size);
				return;
			}

			self->readBody(length);
		});
}

void TcpSession::readBody(std::uint32_t length)
{
	readBodyBuffer_.resize(length);
	auto self = shared_from_this();

	asio::async_read(socket_, asio::buffer(readBodyBuffer_),
		[self](const asio::error_code& error, std::size_t) {
			if (self->closed_) {
				return;
			}
			if (error) {
				self->closeImpl(error);
				return;
			}

			if (self->onMessage_) {
				self->onMessage_(std::move(self->readBodyBuffer_));
			}

			self->readHeader();
		});
}

void TcpSession::writeNext()
{
	auto self = shared_from_this();

	asio::async_write(socket_, asio::buffer(writeQueue_.front()),
		[self](const asio::error_code& error, std::size_t) {
			// 写操作已完成，此时才可以释放队首帧。
			self->writeQueue_.pop_front();

			if (self->closed_ || error) {
				self->writeQueue_.clear();
				if (error) {
					self->closeImpl(error);
				}
				return;
			}

            if (!self->writeQueue_.empty()) {
                self->writeNext();
            } else if (self->draining_) {
                self->finishWrites();
            }
		});
}

void TcpSession::closeImpl(asio::error_code reason)
{
	if (closed_) {
		return;
	}

	closed_ = true;
	asio::error_code ignored;
    drainTimer_.cancel(ignored);
	socket_.close(ignored);

	// 正在发送的帧仍由异步写操作使用，留到写回调里释放。
	if (onClose_) {
		onClose_(reason);
	}
}

void TcpSession::closeAfterWrites()
{
    auto self = shared_from_this();
    asio::post(socket_.get_executor(), [self] {
        if (self->closed_ || self->draining_) {
            return;
        }
        self->draining_ = true;
        self->drainTimer_.expires_after(std::chrono::seconds(2));
        self->drainTimer_.async_wait([self](const asio::error_code& error) {
            if (!error) {
                self->closeImpl(asio::error::timed_out);
            }
        });
        if (self->writeQueue_.empty()) {
            self->finishWrites();
        }
    });
}

void TcpSession::finishWrites()
{
    // Send FIN after queued writes, but keep reading until the peer closes
    // or the deadline expires. Closing a Windows socket immediately can reset it.
    asio::error_code error;
    socket_.shutdown(asio::ip::tcp::socket::shutdown_send, error);
    if (error) {
        closeImpl(error);
    }
}
