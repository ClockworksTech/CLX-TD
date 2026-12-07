#include "clx_receiver.h"

#include <cassert>
#include <cstring>
#include <vector>

static std::string ip2Broadcast(const std::string& ip) {
    size_t pos = ip.find_last_of('.');
    if (pos == std::string::npos)
        return ip;

    std::string broadcast = ip.substr(0, pos + 1);
    broadcast += "255";
    return broadcast;
}

ClxReceiver::ClxReceiver(const OP_NodeInfo* info) {}

ClxReceiver::~ClxReceiver() {
    disconnect();
}

void ClxReceiver::getGeneralInfo(DAT_GeneralInfo* ginfo, const OP_Inputs* inputs, void* reserved) {
    // Cook every frame so newly received packets are reflected immediately.
    ginfo->cookEveryFrame = true;
}

void ClxReceiver::execute(DAT_Output* output, const OP_Inputs* inputs, void* reserved) {
    output->setOutputDataType(DAT_OutDataType::Table);
    auto nEvents = m_Events.size();
    output->setTableSize(18 + (int)nEvents, 5);

    if (strcmp(inputs->getParString("Ip"), m_ip.c_str()) != 0) {
        m_ip = inputs->getParString("Ip");
    }

    // Like the IP, a new port takes effect on the next Reconnect.
    int port = inputs->getParInt("Port");
    if (port > 0 && port <= 65535) {
        m_port = (uint32_t)port;
    }

    if (strlen(inputs->getParString("Ipfilter")) > 0) {
        m_filter = inputs->getParString("Ipfilter");
    } else {
        m_filter.clear();
    }

    if (inputs->getParInt("Multicast") != (m_multicast ? 1 : 0)) {
        m_multicast = inputs->getParInt("Multicast") != 0;
    }

    if (!m_Connected) {
        return;
    }

    output->setCellString(0, 1, "Deck A");
    output->setCellString(0, 2, "Deck B");
    output->setCellString(0, 3, "Deck C");
    output->setCellString(0, 4, "Deck D");

    output->setCellString(1, 0, "Title");
    output->setCellString(2, 0, "Artist");
    output->setCellString(3, 0, "Album");
    output->setCellString(4, 0, "Filepath");
    output->setCellString(5, 0, "Length");
    output->setCellString(6, 0, "Velocity");
    output->setCellString(7, 0, "Position");
    output->setCellString(8, 0, "Position2");
    output->setCellString(9, 0, "NormPos");
    output->setCellString(10, 0, "BPM");
    output->setCellString(11, 0, "EQLow");
    output->setCellString(12, 0, "EQMid");
    output->setCellString(13, 0, "EQHigh");
    output->setCellString(14, 0, "Beat");
    output->setCellString(15, 0, "UpfaderA");
    output->setCellString(16, 0, "UpfaderB");
    output->setCellString(17, 0, "Crossfader");

    output->setCellString(1, 1, m_MetaA.title.c_str());
    output->setCellString(2, 1, m_MetaA.artist.c_str());
    output->setCellString(3, 1, m_MetaA.album.c_str());
    output->setCellString(4, 1, m_MetaA.filepath.c_str());
    output->setCellDouble(5, 1, m_DeckA.length);
    output->setCellDouble(6, 1, m_DeckA.velocity);
    output->setCellDouble(7, 1, m_DeckA.position);
    output->setCellDouble(8, 1, m_DeckA.position2);
    output->setCellDouble(9, 1, m_DeckA.norm_position);
    output->setCellDouble(10, 1, m_DeckA.bpm);
    output->setCellDouble(11, 1, m_DeckA.eqlow);
    output->setCellDouble(12, 1, m_DeckA.eqmid);
    output->setCellDouble(13, 1, m_DeckA.eqhigh);
    output->setCellDouble(14, 1, m_DeckA.beat);
    output->setCellDouble(15, 1, m_Control.upfader_a);
    output->setCellDouble(16, 1, m_Control.upfader_b);
    output->setCellDouble(17, 1, m_Control.crossfader);

    output->setCellString(1, 2, m_MetaB.title.c_str());
    output->setCellString(2, 2, m_MetaB.artist.c_str());
    output->setCellString(3, 2, m_MetaB.album.c_str());
    output->setCellString(4, 2, m_MetaB.filepath.c_str());
    output->setCellDouble(5, 2, m_DeckB.length);
    output->setCellDouble(6, 2, m_DeckB.velocity);
    output->setCellDouble(7, 2, m_DeckB.position);
    output->setCellDouble(8, 2, m_DeckB.position2);
    output->setCellDouble(9, 2, m_DeckB.norm_position);
    output->setCellDouble(10, 2, m_DeckB.bpm);
    output->setCellDouble(11, 2, m_DeckB.eqlow);
    output->setCellDouble(12, 2, m_DeckB.eqmid);
    output->setCellDouble(13, 2, m_DeckB.eqhigh);
    output->setCellDouble(14, 2, m_DeckB.beat);
    output->setCellDouble(15, 2, m_Control.upfader_a);
    output->setCellDouble(16, 2, m_Control.upfader_b);
    output->setCellDouble(17, 2, m_Control.crossfader);

    output->setCellString(1, 3, m_MetaC.title.c_str());
    output->setCellString(2, 3, m_MetaC.artist.c_str());
    output->setCellString(3, 3, m_MetaC.album.c_str());
    output->setCellString(4, 3, m_MetaC.filepath.c_str());
    output->setCellDouble(5, 3, m_DeckC.length);
    output->setCellDouble(6, 3, m_DeckC.velocity);
    output->setCellDouble(7, 3, m_DeckC.position);
    output->setCellDouble(8, 3, m_DeckC.position2);
    output->setCellDouble(9, 3, m_DeckC.norm_position);
    output->setCellDouble(10, 3, m_DeckC.bpm);
    output->setCellDouble(11, 3, m_DeckC.eqlow);
    output->setCellDouble(12, 3, m_DeckC.eqmid);
    output->setCellDouble(13, 3, m_DeckC.eqhigh);
    output->setCellDouble(14, 3, m_DeckC.beat);
    output->setCellDouble(15, 3, m_Control.upfader_a);
    output->setCellDouble(16, 3, m_Control.upfader_b);
    output->setCellDouble(17, 3, m_Control.crossfader);

    output->setCellString(1, 4, m_MetaD.title.c_str());
    output->setCellString(2, 4, m_MetaD.artist.c_str());
    output->setCellString(3, 4, m_MetaD.album.c_str());
    output->setCellString(4, 4, m_MetaD.filepath.c_str());
    output->setCellDouble(5, 4, m_DeckD.length);
    output->setCellDouble(6, 4, m_DeckD.velocity);
    output->setCellDouble(7, 4, m_DeckD.position);
    output->setCellDouble(8, 4, m_DeckD.position2);
    output->setCellDouble(9, 4, m_DeckD.norm_position);
    output->setCellDouble(10, 4, m_DeckD.bpm);
    output->setCellDouble(11, 4, m_DeckD.eqlow);
    output->setCellDouble(12, 4, m_DeckD.eqmid);
    output->setCellDouble(13, 4, m_DeckD.eqhigh);
    output->setCellDouble(14, 4, m_DeckD.beat);
    output->setCellDouble(15, 4, m_Control.upfader_a);
    output->setCellDouble(16, 4, m_Control.upfader_b);
    output->setCellDouble(17, 4, m_Control.crossfader);

    for (size_t i = 0; i < nEvents; i++) {
        auto it = m_Events.begin();
        std::advance(it, i);
        output->setCellString((int)i + 17, 0, it->first.c_str());
        output->setCellDouble((int)i + 17, 1, it->second);
    }
}

int32_t ClxReceiver::getNumInfoCHOPChans(void* reserved1) {
    return 0;
}

void ClxReceiver::getInfoCHOPChan(int index, OP_InfoCHOPChan* chan, void* reserved1) {}

void ClxReceiver::setupParameters(OP_ParameterManager* manager, void* reserved1) {
    {
        OP_StringParameter sp;
        sp.name = "Ip";
        sp.label = "IP";
        sp.defaultValue = m_ip.c_str();
        OP_ParAppendResult res = manager->appendString(sp);
        assert(res == OP_ParAppendResult::Success);
    }

    {
        OP_NumericParameter np;
        np.name = "Port";
        np.label = "Port";
        np.defaultValues[0] = m_port;
        OP_ParAppendResult res = manager->appendInt(np);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Multicast";
        np.label = "Multicast Listen";
        np.defaultValues[0] = 0;
        OP_ParAppendResult res = manager->appendToggle(np);
    }

    {
        OP_StringParameter sp;
        sp.name = "Ipfilter";
        sp.label = "IP Filter";
        sp.defaultValue = "";
        OP_ParAppendResult res = manager->appendString(sp);
        assert(res == OP_ParAppendResult::Success);
    }

    {
        OP_ParAppendResult res = manager->appendPulse("Reconnect");
        assert(res == OP_ParAppendResult::Success);
    }

    {
        OP_NumericParameter np;
        np.name = "Reset";
        np.label = "Reset";
        OP_ParAppendResult res = manager->appendPulse(np);
        assert(res == OP_ParAppendResult::Success);
    }
}

void ClxReceiver::pulsePressed(const char* name, void* reserved1) {
    if (strcmp(name, "Reconnect") == 0) {
        disconnect();
        connect();
    } else if (strcmp(name, "Reset") == 0) {
        disconnect();
    }
}

void ClxReceiver::getErrorString(OP_String* error, void* reserved1) {
    error->setString(m_errorState.c_str());
}

void ClxReceiver::getWarningString(OP_String* warning, void* reserved1) {
    warning->setString(m_warningState.c_str());
}

void ClxReceiver::connect() {
    if (m_Running) {
        m_errorState = "Already running";
        return;
    }

    if (m_ip.empty()) {
        m_errorState = "IP is empty";
        return;
    }

    if (m_port == 0) {
        m_errorState = "Port is 0";
        return;
    }

    // Initialize the socket subsystem (WinSock startup on Windows; no-op
    // elsewhere) once per connection lifetime.
    if (!m_SockStarted) {
        if (!clxsock::startup()) {
            m_errorState = "Socket startup failed";
            return;
        }
        m_SockStarted = true;
    }

    m_Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (m_Socket == INVALID_SOCKET) {
        m_errorState = "Socket creation failed";
        return;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)m_port);

    inet_pton(AF_INET, m_ip.c_str(), &addr.sin_addr);

    auto y = bind(m_Socket, (sockaddr*)&addr, sizeof(addr));

    if (y == SOCKET_ERROR) {
        m_errorState = std::string("Error Creating Socket: ") + std::to_string(clxsock::last_error());
        return;
    }

    if (m_multicast) {
        struct ip_mreq mcast_request;
        inet_pton(AF_INET, "239.0.0.1", &mcast_request.imr_multiaddr);
        inet_pton(AF_INET, m_ip.c_str(), &mcast_request.imr_interface);
        if (setsockopt(m_Socket, IPPROTO_IP, IP_ADD_MEMBERSHIP, (char*)&mcast_request,
                       sizeof(mcast_request)) < 0) {
            m_errorState =
                std::string("Error setting multicast option: ") + std::to_string(clxsock::last_error());
        }
    }

    clxsock::set_recv_timeout(m_Socket, 250);

    m_Connected = true;

    std::string broadcast_ip = ip2Broadcast(m_ip);

    sockaddr_in broadcast_addr{};
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(7000);
    inet_pton(AF_INET, broadcast_ip.c_str(), &broadcast_addr.sin_addr);

    // The join asks senders to resend every deck's metadata, which is what
    // names the tracks (and so their waveforms) for a receiver that just started.
    const char joinPacket[1] = {0x9};
    sendto(m_Socket, joinPacket, 1, 0, (sockaddr*)&broadcast_addr, sizeof(broadcast_addr));
    // A broadcast doesn't reach a sender on this machine (macOS), so listening
    // on loopback or every interface also asks 127.0.0.1 directly.
    if (m_ip.rfind("127.", 0) == 0 || m_ip == "0.0.0.0") {
        sockaddr_in local_addr = broadcast_addr;
        inet_pton(AF_INET, "127.0.0.1", &local_addr.sin_addr);
        sendto(m_Socket, joinPacket, 1, 0, (sockaddr*)&local_addr, sizeof(local_addr));
    }

    // Set before the thread starts, so a disconnect() straight after this
    // can't miss it and leave the thread running.
    m_Running = true;
    m_Thread = std::thread(&ClxReceiver::runThread, this);
}

void ClxReceiver::disconnect() {
    if (m_Running) {
        m_Running = false;
        if (m_Thread.joinable())
            m_Thread.join();
    }

    if (m_Socket != INVALID_SOCKET) {
        clxsock::close_socket(m_Socket);
        m_Socket = INVALID_SOCKET;
    }

    if (m_SockStarted) {
        clxsock::cleanup();
        m_SockStarted = false;
    }

    m_Connected = false;
}

void ClxReceiver::runThread() {
    struct sockaddr_in SenderAddr;
    socklen_t SenderAddrSize = sizeof(SenderAddr);

    msgpack11::MsgPack msgpack;
    Deck_t deck;
    Meta_t meta;
    auto lastRequestCheck = std::chrono::steady_clock::time_point{};

    while (m_Running) {
        char buffer[4096] = {0};
        SenderAddrSize = sizeof(SenderAddr);
        int res = (int)recvfrom(m_Socket, buffer, 4096, 0, (sockaddr*)&SenderAddr, &SenderAddrSize);

        auto now = std::chrono::steady_clock::now();
        if (now - lastRequestCheck >= std::chrono::milliseconds(100)) {
            lastRequestCheck = now;
            sendWaveformRequests();
        }

        if (res == SOCKET_ERROR) {
            int error = clxsock::last_error();
            if (!clxsock::is_timeout(error)) {
                m_warningState = std::string("Error Receiving: ") + std::to_string(error);
            }
            continue;
        }
        if (res <= 0) {
            continue;
        }

        // Skip packets not from the filtered sender IP, when a filter is set.
        char ipStr[INET_ADDRSTRLEN] = {0};
        inet_ntop(AF_INET, &(SenderAddr.sin_addr), ipStr, INET_ADDRSTRLEN);

        if (m_filter != ipStr && !m_filter.empty()) {
            continue;
        }

        std::string err;
        switch (buffer[0]) {
            case 0: {
                msgpack = msgpack.parse(buffer + 1, res - 1, err);
                if (!err.empty()) {
                    m_warningState = err;
                    break;
                }
                m_Control = Control_t::fromMsgPack(msgpack);
                break;
            }

            case 1: {
                msgpack = msgpack.parse(buffer + 1, res - 1, err);
                if (!err.empty()) {
                    m_errorState = err;
                    break;
                }
                deck = Deck_t::fromMsgPack(msgpack);

                if (deck.deck == 1) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_DeckA = deck;
                } else if (deck.deck == 2) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_DeckB = deck;
                } else if (deck.deck == 3) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_DeckC = deck;
                } else if (deck.deck == 4) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_DeckD = deck;
                }
                break;
            }

            case 2: {
                msgpack = msgpack.parse(buffer + 1, res - 1, err);
                if (!err.empty()) {
                    m_errorState = err;
                    break;
                }
                meta = Meta_t::fromMsgPack(msgpack);
                handleMeta(meta, SenderAddr);

                if (meta.deck == 1) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_MetaA = meta;
                } else if (meta.deck == 2) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_MetaB = meta;
                } else if (meta.deck == 3) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_MetaC = meta;
                } else if (meta.deck == 4) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_MetaD = meta;
                }
                break;
            }

            case 4: {
                msgpack = msgpack.parse(buffer + 1, res - 1, err);
                if (!err.empty()) {
                    m_errorState = err;
                    break;
                }
                auto event = Event_t::fromMsgPack(msgpack);
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Events[event.event] = event.value;
                break;
            }

            case 5: {
                handleBinary(reinterpret_cast<const uint8_t*>(buffer) + 1, res - 1, SenderAddr);
                break;
            }
        }
    }
}

Deck_t ClxReceiver::getDeck(int deck) {
    std::lock_guard<std::mutex> lock(m_Mutex);
    if (deck == 1)
        return m_DeckA;
    else if (deck == 2)
        return m_DeckB;
    else if (deck == 3)
        return m_DeckC;
    else if (deck == 4)
        return m_DeckD;
    return Deck_t();
}

Meta_t ClxReceiver::getMeta(int deck) {
    std::lock_guard<std::mutex> lock(m_Mutex);
    if (deck == 1)
        return m_MetaA;
    else if (deck == 2)
        return m_MetaB;
    else if (deck == 3)
        return m_MetaC;
    else if (deck == 4)
        return m_MetaD;
    return Meta_t();
}

Control_t ClxReceiver::getControl() {
    std::lock_guard<std::mutex> lock(m_Mutex);
    return m_Control;
}

bool ClxReceiver::isConnected() {
    std::lock_guard<std::mutex> lock(m_Mutex);
    return m_Connected;
}

// ---------------------------------------------------------------- waveforms

void ClxReceiver::handleMeta(const Meta_t& meta, const sockaddr_in& sender) {
    if (meta.deck < 1 || meta.deck > kDecks)
        return;
    std::string hash = clx::trackHash(meta.title);
    std::lock_guard<std::mutex> lock(m_Mutex);
    DeckTrack& track = m_Tracks[meta.deck - 1];
    track.source = sender;
    track.hasSource = true;
    if (hash != track.hash) {
        track.hash = hash;
        track.requests = 0;
        track.nextRequest = std::chrono::steady_clock::now();
        track.version = ++m_VersionCounter;
    }
}

void ClxReceiver::handleBinary(const uint8_t* data, int size, const sockaddr_in& sender) {
    clx::Fragment fragment;
    if (size <= 0 || !clx::decodeFragment(data, (size_t)size, fragment))
        return;
    if (fragment.type != "waveform")
        return;  // beat grids, cues, leader, chat: not used here

    char ip[INET_ADDRSTRLEN] = {0};
    inet_ntop(AF_INET, &sender.sin_addr, ip, INET_ADDRSTRLEN);
    int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count();
    std::vector<uint8_t> payload;
    if (!m_Reassembler.add(ip, fragment, now, payload))
        return;

    clx::WaveformPayload decoded;
    if (!clx::decodeWaveformPayload(payload, decoded)) {
        m_warningState = "Received a waveform that didn't decode";
        return;
    }
    {
        // A later, lower-resolution or duplicate transmission mustn't replace
        // a waveform we have, unless the sender says it does.
        std::lock_guard<std::mutex> lock(m_Mutex);
        if (!decoded.replace && m_Waveforms.count(decoded.hash))
            return;
    }
    auto waveform = std::make_shared<clx::Waveform>();
    if (!clx::parseRwf(decoded.data, *waveform)) {
        m_warningState = "Received a waveform that didn't parse";
        return;
    }
    waveform->hash = decoded.hash;

    std::lock_guard<std::mutex> lock(m_Mutex);
    m_Waveforms[decoded.hash] = std::move(waveform);
    // Keep the ones on a deck; forget the rest once there are too many.
    if (m_Waveforms.size() > kMaxWaveforms) {
        for (auto it = m_Waveforms.begin(); it != m_Waveforms.end();) {
            bool loaded = false;
            for (const DeckTrack& track : m_Tracks)
                loaded |= track.hash == it->first;
            if (!loaded && it->first != decoded.hash)
                it = m_Waveforms.erase(it);
            else
                ++it;
        }
    }
    bumpVersions(decoded.hash);
}

// Called with m_Mutex held.
void ClxReceiver::bumpVersions(const std::string& hash) {
    for (DeckTrack& track : m_Tracks) {
        if (!hash.empty() && track.hash == hash)
            track.version = ++m_VersionCounter;
    }
}

void ClxReceiver::sendWaveformRequests() {
    struct Request {
        sockaddr_in to;
        uint8_t deck;
    };
    std::vector<Request> requests;
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        auto now = std::chrono::steady_clock::now();
        for (int i = 0; i < kDecks; i++) {
            DeckTrack& track = m_Tracks[i];
            if (track.hash.empty() || !track.hasSource || track.requests >= kMaxWaveformRequests ||
                now < track.nextRequest || m_Waveforms.count(track.hash))
                continue;
            track.requests++;
            track.nextRequest = now + std::chrono::milliseconds(kWaveformRequestIntervalMs);
            requests.push_back({track.source, (uint8_t)(i + 1)});
        }
    }
    for (Request& request : requests) {
        const char packet[2] = {0x03, (char)request.deck};
        for (uint16_t port : {(uint16_t)7000, (uint16_t)m_port}) {
            request.to.sin_port = htons(port);
            sendto(m_Socket, packet, 2, 0, (sockaddr*)&request.to, sizeof(request.to));
        }
    }
}

uint64_t ClxReceiver::getWaveformVersion(int deck) {
    if (deck < 1 || deck > kDecks)
        return 0;
    std::lock_guard<std::mutex> lock(m_Mutex);
    return m_Tracks[deck - 1].version;
}

bool ClxReceiver::getWaveform(int deck, clx::Waveform& out) {
    if (deck < 1 || deck > kDecks)
        return false;
    std::lock_guard<std::mutex> lock(m_Mutex);
    auto it = m_Waveforms.find(m_Tracks[deck - 1].hash);
    if (it == m_Waveforms.end())
        return false;
    out = *it->second;
    return true;
}

std::string ClxReceiver::getTrackHash(int deck) {
    if (deck < 1 || deck > kDecks)
        return std::string();
    std::lock_guard<std::mutex> lock(m_Mutex);
    return m_Tracks[deck - 1].hash;
}

void ClxReceiver::requestWaveform(int deck) {
    if (deck < 1 || deck > kDecks)
        return;
    std::lock_guard<std::mutex> lock(m_Mutex);
    m_Tracks[deck - 1].requests = 0;
    m_Tracks[deck - 1].nextRequest = std::chrono::steady_clock::now();
}
