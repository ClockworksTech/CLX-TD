// CLX receiver — the shared core behind both CLX operators.
//
// `ClxReceiver` is the DAT operator (`Clx`): it listens on a UDP socket for the
// CLX stream a Clockworks sender broadcasts, decodes the MessagePack packets,
// and exposes the latest per-deck state as a table. The CHOP operator
// (`ClxChannels`, see clx_chop.h) reads a ClxReceiver instance's accessors, so
// both plugins compile this same translation unit to guarantee an identical
// object layout across the DAT/CHOP boundary.
#pragma once

#include "socket_compat.h"

#include "TouchDesigner/DAT_CPlusPlusBase.h"

#include <atomic>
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
        meta.filepath = msg["Filepath"].string_value();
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

private:
    void connect();
    void disconnect();
    void runThread();

    std::string m_ip{"127.0.0.1"};
    uint32_t m_port{3650};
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

    std::mutex m_Mutex;
};
