// CLX receiver — the shared core behind all three CLX operators.
//
// `ClxReceiver` is the DAT operator (`Clx`): it listens on a UDP socket for the
// CLX stream a Clockworks sender broadcasts, decodes the MessagePack packets,
// and exposes the latest per-deck state as a table. The CHOP (`ClxChannels`,
// clx_chop.h) and TOP (`ClxWaveformTop`, clx_top.h) read a ClxReceiver
// instance's accessors, so every plugin compiles this same translation unit to
// guarantee an identical object layout across the plugin boundary.
#pragma once

#include "socket_compat.h"

#include "TouchDesigner/DAT_CPlusPlusBase.h"

#include "clx_waveform.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

#include <msgpack11.hpp>

using namespace TD;

struct Deck {
    double velocity;
    double position;
    double position2;
    double norm_position;
    double bpm;
    double length;
    float eqlow;
    float eqmid;
    float eqhigh;
    int deck;
    int beat;

    static Deck fromMsgPack(const msgpack11::MsgPack& msg) {
        Deck deck;
        deck.velocity = msg["Pitch"].float64_value();
        deck.position = msg["Position"].float64_value();
        deck.position2 = msg["Position2"].float64_value();
        deck.norm_position = msg["NormalizedPosition"].float64_value();
        deck.bpm = msg["BPM"].float64_value();
        deck.length = msg["Length"].float64_value();
        deck.eqlow = msg["EQLow"].float32_value();
        deck.eqmid = msg["EQMid"].float32_value();
        deck.eqhigh = msg["EQHigh"].float32_value();
        deck.deck = msg["Deck"].int_value();
        deck.beat = msg["Beat"].int_value();
        return deck;
    }
};
using Deck_t = Deck;

struct Meta {
    int deck;
    std::string title;
    std::string artist;
    std::string album;
    std::string filepath;

    static Meta fromMsgPack(const msgpack11::MsgPack& msg) {
        Meta meta;
        meta.deck = msg["Deck"].int_value();
        meta.title = msg["Title"].string_value();
        meta.artist = msg["Artist"].string_value();
        meta.album = msg["Album"].string_value();
        // The Viewer and Clockworks Server send FilePath.
        meta.filepath = msg["FilePath"].string_value();
        if (meta.filepath.empty()) meta.filepath = msg["Filepath"].string_value();
        return meta;
    }
};
using Meta_t = Meta;

struct Control {
    double upfader_a;
    double upfader_b;
    double crossfader;
    int active;

    static Control fromMsgPack(const msgpack11::MsgPack& msg) {
        Control control;
        control.upfader_a = msg["UpfaderA"].float64_value();
        control.upfader_b = msg["UpfaderB"].float64_value();
        control.crossfader = msg["Crossfader"].float64_value();
        control.active = msg["Active"].int_value();
        return control;
    }
};
using Control_t = Control;

struct Event {
    std::string event;
    uint8_t value;

    static Event fromMsgPack(const msgpack11::MsgPack& msg) {
        Event event;
        event.event = msg["Event"].string_value();
        event.value = msg["Value"].uint8_value();
        return event;
    }
};
using Event_t = Event;

class ClxReceiver : public DAT_CPlusPlusBase {
public:
    explicit ClxReceiver(const OP_NodeInfo* info);
    virtual ~ClxReceiver();

    virtual void getGeneralInfo(DAT_GeneralInfo*, const OP_Inputs*, void*) override;
    virtual void execute(DAT_Output*, const OP_Inputs*, void* reserved) override;

    virtual int32_t getNumInfoCHOPChans(void* reserved1) override;
    virtual void getInfoCHOPChan(int index, OP_InfoCHOPChan* chan, void* reserved1) override;

    virtual void setupParameters(OP_ParameterManager* manager, void* reserved1) override;
    virtual void pulsePressed(const char* name, void* reserved1) override;
    virtual void getErrorString(OP_String* error, void* reserved1) override;
    virtual void getWarningString(OP_String* warning, void* reserved1) override;

    // Accessors read by the CHOP operator across the plugin boundary.
    Deck_t getDeck(int deck);
    Meta_t getMeta(int deck);
    Control_t getControl();
    bool isConnected();

    // Waveforms, read by the CLX Waveform TOP. The version changes whenever the
    // deck's track or that track's waveform does (0: no track yet), so a reader
    // only copies the waveform when it changed.
    uint64_t getWaveformVersion(int deck);
    // A copy of the deck's waveform. False while it hasn't arrived.
    bool getWaveform(int deck, clx::Waveform& out);
    std::string getTrackHash(int deck);
    // Asks the deck's sender for its waveform again, restarting the retries.
    void requestWaveform(int deck);

private:
    void connect();
    void disconnect();
    void runThread();
    void handleBinary(const uint8_t* data, int size, const sockaddr_in& sender);
    void handleMeta(const Meta_t& meta, const sockaddr_in& sender);
    void sendWaveformRequests();
    void bumpVersions(const std::string& hash);

    static constexpr int kDecks = 4;
    // Waveforms come only on request: [0x03, deck] to the sender's command
    // port (a Viewer relaying the stream answers on the CLX port instead).
    static constexpr int kMaxWaveformRequests = 5;
    static constexpr int kWaveformRequestIntervalMs = 5000;
    static constexpr size_t kMaxWaveforms = 16;

    struct DeckTrack {
        std::string hash;  // trackHash(title); "" without a title
        sockaddr_in source{};  // who sent the deck's Meta
        bool hasSource = false;
        int requests = 0;
        std::chrono::steady_clock::time_point nextRequest{};
        uint64_t version = 0;
    };

    std::string m_ip{"127.0.0.1"};
    std::atomic<uint32_t> m_port{3650};  // read by the receive thread too
    std::string m_filter{""};
    bool m_multicast{false};

    std::string m_errorState;
    std::string m_warningState;

    std::atomic_bool m_Running{false};
    std::thread m_Thread;

    bool m_Connected{false};
    bool m_SockStarted{false};
    SOCKET m_Socket{INVALID_SOCKET};

    Deck_t m_DeckA{};
    Deck_t m_DeckB{};
    Deck_t m_DeckC{};
    Deck_t m_DeckD{};

    Meta_t m_MetaA{};
    Meta_t m_MetaB{};
    Meta_t m_MetaC{};
    Meta_t m_MetaD{};

    Control_t m_Control{};

    std::unordered_map<std::string, uint8_t> m_Events;

    // Guarded by m_Mutex. The reassembler is used by the receive thread only.
    DeckTrack m_Tracks[kDecks];
    std::unordered_map<std::string, std::shared_ptr<const clx::Waveform>> m_Waveforms;
    uint64_t m_VersionCounter{0};
    clx::Reassembler m_Reassembler;

    std::mutex m_Mutex;
};
