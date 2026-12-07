#include <limits>
#include <stdexcept>
#include"JsonCodec.h"
#include<nlohmann/json.hpp>



PingMessage decodePing(const std::string& text) {
	const auto root = nlohmann::json::parse(text);

	if (!root.is_object()) {
		throw std::invalid_argument("PING message must be a JSON object");
	}

	const auto& type = root.at("type");
	if (!type.is_string() || type != "PING") {
		throw std::invalid_argument("type must be PING");
	}

	const auto& version = root.at("v");
	if (!version.is_number_integer() || version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const auto& requestId = root.at("requestId");
	if (!requestId.is_string()) {
		throw std::invalid_argument("requestId must be a string");
	}

	const auto& payload = root.at("payload");
	if (!payload.is_object()) {
		throw std::invalid_argument("payload must be a JSON object");
	}

	const auto& timestamp = payload.at("timestamp");
	if (!timestamp.is_number_integer()) {
		throw std::invalid_argument("payload.timestamp must be an integer");
	}


	const auto maxTimestamp =
		static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

	if (timestamp.is_number_unsigned() &&
		timestamp.get<std::uint64_t>() > maxTimestamp) {
		throw std::invalid_argument("payload.timestamp exceeds int64_t range");
	}

	return PingMessage{
		ProtocolVersion,
		requestId.get<std::string>(),
		timestamp.get<std::int64_t>()
	};

}

std::string incodePing(const PingMessage& message) {

	if (message.version != ProtocolVersion) {
		throw std::invalid_argument("v must be the supported protocol version");
	}

	const nlohmann::json payload = {
		{"timestamp", message.timestamp}
	};

	const nlohmann::json root = {
		{"v", message.version},
		{"type", "PING"},
		{"requestId", message.requestId},
		{"payload", payload}
	};

	return root.dump();


}

