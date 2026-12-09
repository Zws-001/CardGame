#include <asio.hpp>
#include <exception>
#include <iostream>

int main()
{
    try {
        asio::io_context io;
        const asio::ip::tcp::endpoint endpoint(
            asio::ip::address_v4::loopback(), 0
        );
        asio::ip::tcp::acceptor listener(io, endpoint);

        std::cout << "Asio TCP listening on "
            << listener.local_endpoint() << '\n';
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}