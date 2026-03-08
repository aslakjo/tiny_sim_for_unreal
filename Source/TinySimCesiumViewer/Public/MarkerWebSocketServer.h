#pragma once

#include "Containers/Queue.h"
#include "MarkerTypes.h"

class FSocket;

struct FMarkerDynamicUpdateMessage
{
    FString FeatureId;
    FMarkerDynamicState DynamicState;
};

class FMarkerWebSocketServer
{
public:
    FMarkerWebSocketServer();
    ~FMarkerWebSocketServer();

    bool Start(int32 InPort);
    void Stop();
    void Tick();

    bool DequeueUpdate(FMarkerDynamicUpdateMessage& OutUpdate);
    bool IsRunning() const { return bRunning; }

private:
    bool AcceptClient();
    void DisconnectClient();
    bool ReadIncomingBytes();
    bool TryCompleteHandshake();
    bool TryParseFrame();
    bool ParseUpdateJson(const FString& JsonPayload, FMarkerDynamicUpdateMessage& OutUpdate);
    bool SendHandshakeResponse(const FString& ClientKey) const;
    bool SendControlFrame(uint8 Opcode, const TArray<uint8>& Payload) const;
    FString ComputeWebSocketAccept(const FString& ClientKey) const;

private:
    int32 Port = 65522;
    bool bRunning = false;
    bool bHandshakeComplete = false;

    FSocket* ListenSocket = nullptr;
    FSocket* ClientSocket = nullptr;

    TArray<uint8> IncomingBuffer;
    TQueue<FMarkerDynamicUpdateMessage, EQueueMode::Spsc> UpdateQueue;
};
