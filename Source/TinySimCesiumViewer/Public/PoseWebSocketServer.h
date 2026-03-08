#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "PoseTypes.h"

class FSocket;

class FPoseWebSocketServer
{
public:
    FPoseWebSocketServer();
    ~FPoseWebSocketServer();

    bool Start(int32 InPort);
    void Stop();
    void Tick();

    bool DequeuePose(FPoseSample& OutPose);
    bool IsRunning() const { return bRunning; }

private:
    bool AcceptClient();
    void DisconnectClient();
    bool ReadIncomingBytes();
    bool TryCompleteHandshake();
    bool TryParseFrame();
    bool ParsePoseJson(const FString& JsonPayload, FPoseSample& OutPose);
    bool SendHandshakeResponse(const FString& ClientKey) const;
    bool SendControlFrame(uint8 Opcode, const TArray<uint8>& Payload) const;
    FString ComputeWebSocketAccept(const FString& ClientKey) const;

private:
    int32 Port = 67521;
    bool bRunning = false;
    bool bHandshakeComplete = false;
    int64 LastAcceptedTimestampMs = 0;

    FSocket* ListenSocket = nullptr;
    FSocket* ClientSocket = nullptr;

    TArray<uint8> IncomingBuffer;
    TQueue<FPoseSample, EQueueMode::Spsc> PoseQueue;
};
