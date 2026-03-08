#include "PoseWebSocketServer.h"

#include "Dom/JsonObject.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IPv4/IPv4Address.h"
#include "IPAddress.h"
#include "JsonObjectConverter.h"
#include "JsonUtilities.h"
#include "Misc/Base64.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace
{
    static constexpr ANSICHAR WebSocketGuid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

    double CompassHeadingToEastSouthUpYawDeg(double CompassHeadingDeg)
    {
        const double NormalizedCompassHeading = FRotator::ClampAxis(CompassHeadingDeg);
        return FRotator::NormalizeAxis(NormalizedCompassHeading - 90.0);
    }

    uint16 ReadUInt16BigEndian(const uint8* Data)
    {
        return (static_cast<uint16>(Data[0]) << 8) | static_cast<uint16>(Data[1]);
    }

    uint64 ReadUInt64BigEndian(const uint8* Data)
    {
        uint64 Result = 0;
        for (int32 Index = 0; Index < 8; ++Index)
        {
            Result = (Result << 8) | static_cast<uint64>(Data[Index]);
        }
        return Result;
    }
}

FPoseWebSocketServer::FPoseWebSocketServer() = default;

FPoseWebSocketServer::~FPoseWebSocketServer()
{
    Stop();
}

bool FPoseWebSocketServer::Start(int32 InPort)
{
    Stop();

    if (InPort <= 0 || InPort > 65535)
    {
        UE_LOG(LogTemp, Error, TEXT("Invalid websocket port %d. Valid range is 1-65535."), InPort);
        return false;
    }

    Port = InPort;
    LastAcceptedTimestampMs = 0;
    IncomingBuffer.Reset();
    bHandshakeComplete = false;

    ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!SocketSubsystem)
    {
        UE_LOG(LogTemp, Error, TEXT("No socket subsystem available."));
        return false;
    }

    TSharedRef<FInternetAddr> ListenAddr = SocketSubsystem->CreateInternetAddr();
    ListenAddr->SetAnyAddress();
    ListenAddr->SetPort(static_cast<uint16>(Port));

    ListenSocket = SocketSubsystem->CreateSocket(NAME_Stream, TEXT("PoseWebSocketListen"), false);
    if (!ListenSocket)
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to create listen socket."));
        return false;
    }

    ListenSocket->SetReuseAddr(true);
    ListenSocket->SetNonBlocking(true);
    ListenSocket->SetRecvErr();

    if (!ListenSocket->Bind(*ListenAddr))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to bind websocket listen socket on port %d."), Port);
        Stop();
        return false;
    }

    if (!ListenSocket->Listen(1))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to listen on websocket port %d."), Port);
        Stop();
        return false;
    }

    bRunning = true;
    UE_LOG(LogTemp, Log, TEXT("Pose websocket server started on port %d."), Port);
    return true;
}

void FPoseWebSocketServer::Stop()
{
    bRunning = false;
    bHandshakeComplete = false;
    LastAcceptedTimestampMs = 0;

    DisconnectClient();

    if (ListenSocket)
    {
        ListenSocket->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(ListenSocket);
        ListenSocket = nullptr;
    }

    IncomingBuffer.Reset();
}

void FPoseWebSocketServer::Tick()
{
    if (!bRunning || !ListenSocket)
    {
        return;
    }

    if (!ClientSocket)
    {
        AcceptClient();
        return;
    }

    if (!ReadIncomingBytes())
    {
        DisconnectClient();
        return;
    }

    if (!bHandshakeComplete)
    {
        if (!TryCompleteHandshake())
        {
            return;
        }
    }

    while (TryParseFrame())
    {
    }
}

bool FPoseWebSocketServer::DequeuePose(FPoseSample& OutPose)
{
    return PoseQueue.Dequeue(OutPose);
}

bool FPoseWebSocketServer::AcceptClient()
{
    bool bHasPending = false;
    if (!ListenSocket->HasPendingConnection(bHasPending) || !bHasPending)
    {
        return false;
    }

    ClientSocket = ListenSocket->Accept(TEXT("PoseWebSocketClient"));
    if (!ClientSocket)
    {
        return false;
    }

    ClientSocket->SetNonBlocking(true);
    ClientSocket->SetRecvErr();
    IncomingBuffer.Reset();
    bHandshakeComplete = false;

    UE_LOG(LogTemp, Log, TEXT("Pose websocket client connected."));
    return true;
}

void FPoseWebSocketServer::DisconnectClient()
{
    bHandshakeComplete = false;
    IncomingBuffer.Reset();

    if (ClientSocket)
    {
        ClientSocket->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(ClientSocket);
        ClientSocket = nullptr;
    }
}

bool FPoseWebSocketServer::ReadIncomingBytes()
{
    check(ClientSocket);

    uint8 TempBuffer[2048];
    int32 BytesRead = 0;

    while (ClientSocket->Recv(TempBuffer, sizeof(TempBuffer), BytesRead, ESocketReceiveFlags::None))
    {
        if (BytesRead <= 0)
        {
            break;
        }
        IncomingBuffer.Append(TempBuffer, BytesRead);
        BytesRead = 0;
    }

    const ESocketConnectionState State = ClientSocket->GetConnectionState();
    return State == ESocketConnectionState::SCS_Connected;
}

bool FPoseWebSocketServer::TryCompleteHandshake()
{
    static const FTCHARToUTF8 HeaderDelimiterUtf8(TEXT("\r\n\r\n"));
    const char* Delimiter = HeaderDelimiterUtf8.Get();
    const int32 DelimiterLen = HeaderDelimiterUtf8.Length();

    int32 HeaderEndIndex = INDEX_NONE;
    for (int32 Index = 0; Index <= IncomingBuffer.Num() - DelimiterLen; ++Index)
    {
        if (FMemory::Memcmp(IncomingBuffer.GetData() + Index, Delimiter, DelimiterLen) == 0)
        {
            HeaderEndIndex = Index + DelimiterLen;
            break;
        }
    }

    if (HeaderEndIndex == INDEX_NONE)
    {
        return false;
    }

    const FUTF8ToTCHAR HeaderText(reinterpret_cast<const ANSICHAR*>(IncomingBuffer.GetData()), HeaderEndIndex);
    const FString Headers(HeaderText.Length(), HeaderText.Get());
    FString KeyLine;
    if (!Headers.Split(TEXT("Sec-WebSocket-Key:"), nullptr, &KeyLine))
    {
        UE_LOG(LogTemp, Warning, TEXT("Invalid websocket handshake: missing key."));
        DisconnectClient();
        return false;
    }

    FString ClientKey;
    if (!KeyLine.Split(TEXT("\r\n"), &ClientKey, nullptr))
    {
        UE_LOG(LogTemp, Warning, TEXT("Invalid websocket handshake: malformed key line."));
        DisconnectClient();
        return false;
    }

    ClientKey = ClientKey.TrimStartAndEnd();
    if (ClientKey.IsEmpty() || !SendHandshakeResponse(ClientKey))
    {
        UE_LOG(LogTemp, Warning, TEXT("Failed websocket handshake response."));
        DisconnectClient();
        return false;
    }

    IncomingBuffer.RemoveAt(0, HeaderEndIndex, EAllowShrinking::No);
    bHandshakeComplete = true;
    UE_LOG(LogTemp, Log, TEXT("Websocket handshake completed."));
    return true;
}

bool FPoseWebSocketServer::TryParseFrame()
{
    if (IncomingBuffer.Num() < 2)
    {
        return false;
    }

    const uint8 Byte1 = IncomingBuffer[0];
    const uint8 Byte2 = IncomingBuffer[1];
    const uint8 Opcode = Byte1 & 0x0F;
    const bool bMasked = (Byte2 & 0x80) != 0;

    uint64 PayloadLength = static_cast<uint64>(Byte2 & 0x7F);
    int32 HeaderLength = 2;

    if (PayloadLength == 126)
    {
        if (IncomingBuffer.Num() < HeaderLength + 2)
        {
            return false;
        }
        PayloadLength = ReadUInt16BigEndian(IncomingBuffer.GetData() + HeaderLength);
        HeaderLength += 2;
    }
    else if (PayloadLength == 127)
    {
        if (IncomingBuffer.Num() < HeaderLength + 8)
        {
            return false;
        }
        PayloadLength = ReadUInt64BigEndian(IncomingBuffer.GetData() + HeaderLength);
        HeaderLength += 8;
    }

    uint8 Mask[4] = {0, 0, 0, 0};
    if (bMasked)
    {
        if (IncomingBuffer.Num() < HeaderLength + 4)
        {
            return false;
        }
        FMemory::Memcpy(Mask, IncomingBuffer.GetData() + HeaderLength, 4);
        HeaderLength += 4;
    }

    const uint64 TotalLength = static_cast<uint64>(HeaderLength) + PayloadLength;
    if (PayloadLength > static_cast<uint64>(MAX_int32) || static_cast<uint64>(IncomingBuffer.Num()) < TotalLength)
    {
        return false;
    }

    TArray<uint8> Payload;
    Payload.Append(IncomingBuffer.GetData() + HeaderLength, static_cast<int32>(PayloadLength));
    IncomingBuffer.RemoveAt(0, static_cast<int32>(TotalLength), EAllowShrinking::No);

    if (bMasked)
    {
        for (int32 Index = 0; Index < Payload.Num(); ++Index)
        {
            Payload[Index] ^= Mask[Index % 4];
        }
    }

    if (Opcode == 0x8)
    {
        DisconnectClient();
        return false;
    }

    if (Opcode == 0x9)
    {
        SendControlFrame(0xA, Payload);
        return true;
    }

    if (Opcode != 0x1)
    {
        return true;
    }

    const FUTF8ToTCHAR JsonText(reinterpret_cast<const ANSICHAR*>(Payload.GetData()), Payload.Num());
    const FString JsonPayload(JsonText.Length(), JsonText.Get());
    FPoseSample Pose;
    if (ParsePoseJson(JsonPayload, Pose))
    {
        PoseQueue.Enqueue(Pose);
    }

    return true;
}

bool FPoseWebSocketServer::ParsePoseJson(const FString& JsonPayload, FPoseSample& OutPose)
{
    TSharedPtr<FJsonObject> JsonObject;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonPayload);

    if (!FJsonSerializer::Deserialize(Reader, JsonObject) || !JsonObject.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("Received invalid pose JSON."));
        return false;
    }

    double TimestampMsAsDouble = 0.0;
    if (!JsonObject->TryGetNumberField(TEXT("timestamp_ms"), TimestampMsAsDouble))
    {
        UE_LOG(LogTemp, Warning, TEXT("Pose JSON missing timestamp_ms."));
        return false;
    }

    FPoseSample Pose;
    Pose.TimestampMs = static_cast<int64>(FMath::Max(0.0, TimestampMsAsDouble));

    if (Pose.TimestampMs <= LastAcceptedTimestampMs)
    {
        return false;
    }

    double HeightM = 0.0;
    const bool bHasHeight =
        JsonObject->TryGetNumberField(TEXT("height"), HeightM)
        || JsonObject->TryGetNumberField(TEXT("height_m"), HeightM)
        || JsonObject->TryGetNumberField(TEXT("altitude_m"), HeightM);

    if (!JsonObject->TryGetNumberField(TEXT("latitude_deg"), Pose.LatitudeDeg)
        || !JsonObject->TryGetNumberField(TEXT("longitude_deg"), Pose.LongitudeDeg)
        || !bHasHeight
        || !JsonObject->TryGetNumberField(TEXT("roll_deg"), Pose.RollDeg)
        || !JsonObject->TryGetNumberField(TEXT("pitch_deg"), Pose.PitchDeg)
        || !JsonObject->TryGetNumberField(TEXT("heading_deg"), Pose.HeadingDeg))
    {
        UE_LOG(LogTemp, Warning, TEXT("Pose JSON missing required fields."));
        return false;
    }
    Pose.AltitudeM = HeightM;

    if (!IsPoseSampleFinite(Pose) || !IsPoseSampleRangeValid(Pose))
    {
        UE_LOG(LogTemp, Warning, TEXT("Pose JSON has invalid value ranges."));
        return false;
    }

    // Incoming heading is compass heading (0=north, 90=east); convert to ESU yaw.
    Pose.HeadingDeg = CompassHeadingToEastSouthUpYawDeg(Pose.HeadingDeg);

    LastAcceptedTimestampMs = Pose.TimestampMs;
    OutPose = Pose;
    return true;
}

bool FPoseWebSocketServer::SendHandshakeResponse(const FString& ClientKey) const
{
    if (!ClientSocket)
    {
        return false;
    }

    const FString AcceptValue = ComputeWebSocketAccept(ClientKey);
    const FString Response =
        TEXT("HTTP/1.1 101 Switching Protocols\r\n")
        TEXT("Upgrade: websocket\r\n")
        TEXT("Connection: Upgrade\r\n")
        TEXT("Sec-WebSocket-Accept: ") + AcceptValue + TEXT("\r\n\r\n");

    FTCHARToUTF8 ResponseUtf8(*Response);
    int32 BytesSent = 0;
    return ClientSocket->Send(reinterpret_cast<const uint8*>(ResponseUtf8.Get()), ResponseUtf8.Length(), BytesSent)
        && BytesSent == ResponseUtf8.Length();
}

bool FPoseWebSocketServer::SendControlFrame(uint8 Opcode, const TArray<uint8>& Payload) const
{
    if (!ClientSocket)
    {
        return false;
    }

    TArray<uint8> Frame;
    Frame.Reserve(2 + Payload.Num());
    Frame.Add(static_cast<uint8>(0x80 | (Opcode & 0x0F)));

    if (Payload.Num() <= 125)
    {
        Frame.Add(static_cast<uint8>(Payload.Num()));
    }
    else
    {
        return false;
    }

    Frame.Append(Payload);

    int32 BytesSent = 0;
    return ClientSocket->Send(Frame.GetData(), Frame.Num(), BytesSent) && BytesSent == Frame.Num();
}

FString FPoseWebSocketServer::ComputeWebSocketAccept(const FString& ClientKey) const
{
    const FString KeyWithGuid = ClientKey + UTF8_TO_TCHAR(WebSocketGuid);
    FTCHARToUTF8 KeyUtf8(*KeyWithGuid);

    uint8 Sha1Hash[20];
    FSHA1::HashBuffer(KeyUtf8.Get(), KeyUtf8.Length(), Sha1Hash);

    return FBase64::Encode(Sha1Hash, UE_ARRAY_COUNT(Sha1Hash));
}
