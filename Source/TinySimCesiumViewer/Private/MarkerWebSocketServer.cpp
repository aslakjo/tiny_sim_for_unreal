#include "MarkerWebSocketServer.h"

#include "Dom/JsonObject.h"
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

FMarkerWebSocketServer::FMarkerWebSocketServer() = default;

FMarkerWebSocketServer::~FMarkerWebSocketServer()
{
    Stop();
}

bool FMarkerWebSocketServer::Start(int32 InPort)
{
    Stop();

    if (InPort <= 0 || InPort > 65535)
    {
        UE_LOG(LogTemp, Error, TEXT("Invalid marker websocket port %d. Valid range is 1-65535."), InPort);
        return false;
    }

    Port = InPort;
    IncomingBuffer.Reset();
    bHandshakeComplete = false;

    ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!SocketSubsystem)
    {
        UE_LOG(LogTemp, Error, TEXT("No socket subsystem available for marker websocket."));
        return false;
    }

    TSharedRef<FInternetAddr> ListenAddr = SocketSubsystem->CreateInternetAddr();
    ListenAddr->SetAnyAddress();
    ListenAddr->SetPort(static_cast<uint16>(Port));

    ListenSocket = SocketSubsystem->CreateSocket(NAME_Stream, TEXT("MarkerWebSocketListen"), false);
    if (!ListenSocket)
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to create marker websocket listen socket."));
        return false;
    }

    ListenSocket->SetReuseAddr(true);
    ListenSocket->SetNonBlocking(true);
    ListenSocket->SetRecvErr();

    if (!ListenSocket->Bind(*ListenAddr))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to bind marker websocket listen socket on port %d."), Port);
        Stop();
        return false;
    }

    if (!ListenSocket->Listen(1))
    {
        UE_LOG(LogTemp, Error, TEXT("Failed to listen on marker websocket port %d."), Port);
        Stop();
        return false;
    }

    bRunning = true;
    UE_LOG(LogTemp, Log, TEXT("Marker websocket server started on port %d."), Port);
    return true;
}

void FMarkerWebSocketServer::Stop()
{
    bRunning = false;
    bHandshakeComplete = false;

    DisconnectClient();

    if (ListenSocket)
    {
        ListenSocket->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(ListenSocket);
        ListenSocket = nullptr;
    }

    IncomingBuffer.Reset();
}

void FMarkerWebSocketServer::Tick()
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

bool FMarkerWebSocketServer::DequeueUpdate(FMarkerDynamicUpdateMessage& OutUpdate)
{
    return UpdateQueue.Dequeue(OutUpdate);
}

bool FMarkerWebSocketServer::AcceptClient()
{
    bool bHasPending = false;
    if (!ListenSocket->HasPendingConnection(bHasPending) || !bHasPending)
    {
        return false;
    }

    ClientSocket = ListenSocket->Accept(TEXT("MarkerWebSocketClient"));
    if (!ClientSocket)
    {
        return false;
    }

    ClientSocket->SetNonBlocking(true);
    ClientSocket->SetRecvErr();
    IncomingBuffer.Reset();
    bHandshakeComplete = false;

    UE_LOG(LogTemp, Log, TEXT("Marker websocket client connected."));
    return true;
}

void FMarkerWebSocketServer::DisconnectClient()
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

bool FMarkerWebSocketServer::ReadIncomingBytes()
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

bool FMarkerWebSocketServer::TryCompleteHandshake()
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
        UE_LOG(LogTemp, Warning, TEXT("Invalid marker websocket handshake: missing key."));
        DisconnectClient();
        return false;
    }

    FString ClientKey;
    if (!KeyLine.Split(TEXT("\r\n"), &ClientKey, nullptr))
    {
        UE_LOG(LogTemp, Warning, TEXT("Invalid marker websocket handshake: malformed key line."));
        DisconnectClient();
        return false;
    }

    ClientKey = ClientKey.TrimStartAndEnd();
    if (ClientKey.IsEmpty() || !SendHandshakeResponse(ClientKey))
    {
        UE_LOG(LogTemp, Warning, TEXT("Failed marker websocket handshake response."));
        DisconnectClient();
        return false;
    }

    IncomingBuffer.RemoveAt(0, HeaderEndIndex, EAllowShrinking::No);
    bHandshakeComplete = true;
    UE_LOG(LogTemp, Log, TEXT("Marker websocket handshake completed."));
    return true;
}

bool FMarkerWebSocketServer::TryParseFrame()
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
    FMarkerDynamicUpdateMessage Update;
    if (ParseUpdateJson(JsonPayload, Update))
    {
        UpdateQueue.Enqueue(Update);
    }

    return true;
}

bool FMarkerWebSocketServer::ParseUpdateJson(const FString& JsonPayload, FMarkerDynamicUpdateMessage& OutUpdate)
{
    TSharedPtr<FJsonObject> JsonObject;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonPayload);

    if (!FJsonSerializer::Deserialize(Reader, JsonObject) || !JsonObject.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("Received invalid marker update JSON."));
        return false;
    }

    FString FeatureId;
    if (!JsonObject->TryGetStringField(TEXT("id"), FeatureId) || FeatureId.IsEmpty())
    {
        return false;
    }

    double TimestampMsAsDouble = 0.0;
    if (!JsonObject->TryGetNumberField(TEXT("timestamp_ms"), TimestampMsAsDouble))
    {
        return false;
    }

    FMarkerDynamicState State;
    State.TimestampMs = static_cast<int64>(FMath::Max(0.0, TimestampMsAsDouble));
    JsonObject->TryGetNumberField(TEXT("speed_mps"), State.SpeedMps);
    JsonObject->TryGetNumberField(TEXT("turn_rate_deg_s"), State.TurnRateDegPerSec);
    JsonObject->TryGetNumberField(TEXT("heading_deg"), State.HeadingDeg);

    double AltitudeM = 0.0;
    const bool bHasAltitude =
        JsonObject->TryGetNumberField(TEXT("altitude_m"), AltitudeM)
        || JsonObject->TryGetNumberField(TEXT("height_m"), AltitudeM);

    if (JsonObject->TryGetNumberField(TEXT("latitude_deg"), State.LatitudeDeg)
        && JsonObject->TryGetNumberField(TEXT("longitude_deg"), State.LongitudeDeg)
        && bHasAltitude)
    {
        State.AltitudeM = AltitudeM;
        State.bHasPose = IsMarkerLatLonValid(State.LatitudeDeg, State.LongitudeDeg);
    }

    OutUpdate.FeatureId = MoveTemp(FeatureId);
    OutUpdate.DynamicState = State;
    return true;
}

bool FMarkerWebSocketServer::SendHandshakeResponse(const FString& ClientKey) const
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

bool FMarkerWebSocketServer::SendControlFrame(uint8 Opcode, const TArray<uint8>& Payload) const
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

FString FMarkerWebSocketServer::ComputeWebSocketAccept(const FString& ClientKey) const
{
    const FString KeyWithGuid = ClientKey + UTF8_TO_TCHAR(WebSocketGuid);
    FTCHARToUTF8 KeyUtf8(*KeyWithGuid);

    uint8 Sha1Hash[20];
    FSHA1::HashBuffer(KeyUtf8.Get(), KeyUtf8.Length(), Sha1Hash);

    return FBase64::Encode(Sha1Hash, UE_ARRAY_COUNT(Sha1Hash));
}
