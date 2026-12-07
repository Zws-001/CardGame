#pragma once
#include<string>
#include<cstdint>

inline const int ProtocolVersion = 1;


struct PingMessage
{

	int version = ProtocolVersion;
	std::string requestId;
	std::int64_t timestamp = 0;

};


struct JoinRequestMessage
{
	int version = ProtocolVersion;
	std::string requestId;
	std::string nickname;
	std::string contentVersion;
};