#pragma once
#include<string>
#include"Protocol.h"

//解析string，返回PingMessge
PingMessage decodePing(const std::string& text);

//解析PingMessge，返回string
std::string incodePing(const PingMessage& message);

//将进入申请变为JoinRequestMessage
JoinRequestMessage decodeJoinRequest(const std::string& text);

//解析进入申请，变为string
std::string encodeJoinRequest(const JoinRequestMessage& message);

//将进入回复变为JoinRequestMessage
JoinResponseMessage decodeJoinResponse(const std::string& text);

//解析进入回复，变为string
std::string encodeJoinResponse(const JoinResponseMessage& response);

//解析房间状态，变为string
std::string encodeRoomState(const RoomSnapshot& state);

//将房间状态变为RoomSnapshot
RoomSnapshot decodeRoomState(const std::string& text);

SelectCharacterRequest decodeSelectCharacterRequest(const std::string& text);
std::string encodeSelectCharacterRequest(const SelectCharacterRequest& request);
ReadyRequest decodeReadyRequest(const std::string& text);
std::string encodeReadyRequest(const ReadyRequest& request);
std::string encodeRoomCommandResponse(const RoomCommandResponse& response);
