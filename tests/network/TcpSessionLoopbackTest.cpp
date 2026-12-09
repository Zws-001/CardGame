#include "network/TcpSession.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

int main()
{
	try {
		using asio::ip::tcp;

		asio::io_context io;
		tcp::acceptor listener(
			io, tcp::endpoint(asio::ip::address_v4::loopback(), 0));

		tcp::socket senderSocket(io);
		senderSocket.connect(listener.local_endpoint());

		tcp::socket receiverSocket(io);
		listener.accept(receiverSocket);
		listener.close();

		const std::array<std::string, 2> expected{
			R"({"v":1,"type":"PING","requestId":"ping-001","payload":{"timestamp":1796562000000}})",
			R"({"v":1,"type":"PING","requestId":"ping-002-longer","payload":{"timestamp":1796562000001}})"
		};

		asio::steady_timer timeout(io);
		std::shared_ptr<TcpSession> sender;
		std::shared_ptr<TcpSession> receiver;
		std::size_t receivedCount = 0;
		bool finished = false;
		int exitCode = 1;

		const auto finish = [&](bool passed) {
			if (finished) {
				return;
			}

			finished = true;
			exitCode = passed ? 0 : 1;
			timeout.cancel();
			sender->close();
			receiver->close();
			};

		const auto onClose = [&](asio::error_code error) {
			if (!finished) {
				std::cerr << "Connection closed before the test finished: "
					<< error.message() << '\n';
				finish(false);
			}
			};

		sender = std::make_shared<TcpSession>(
			std::move(senderSocket), TcpSession::MessageHandler{}, onClose);

		receiver = std::make_shared<TcpSession>(
			std::move(receiverSocket),
			[&](std::string payload) {
				if (finished) {
					return;
				}

				if (payload != expected[receivedCount]) {
					std::cerr << "Message " << (receivedCount + 1)
						<< " did not match\n"
						<< "Expected: " << expected[receivedCount] << '\n'
						<< "Received: " << payload << '\n';
					finish(false);
					return;
				}

				++receivedCount;
				std::cout << "Received message " << receivedCount << '\n';

				if (receivedCount == expected.size()) {
					std::cout << "PASS: both messages arrived intact and in order\n";
					finish(true);
				}
			},
			onClose);

		timeout.expires_after(std::chrono::seconds(5));
		timeout.async_wait([&](const asio::error_code& error) {
			if (!error && !finished) {
				std::cerr << "Timed out after receiving " << receivedCount
					<< " of " << expected.size() << " messages\n";
				finish(false);
			}
			});

		sender->start();
		receiver->start();

		sender->enqueueWrite(expected[0]);
		sender->enqueueWrite(expected[1]);

		io.run();
		return exitCode;
	}
	catch (const std::exception& error) {
		std::cerr << "Loopback test failed: " << error.what() << '\n';
		return 1;
	}
}