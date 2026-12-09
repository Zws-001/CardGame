#include <iostream>
#include <string>
#include <nlohmann/json.hpp>

int main()
{
	const auto ping = nlohmann::json::parse(
		R"({"v":1,"type":"PING","requestId":"ping-001","payload":{"timestamp":1796562000000}})"
	);

	std::cout << ping.at("type").get<std::string>() << '\n';
	std::cout << ping.dump() << '\n';
}