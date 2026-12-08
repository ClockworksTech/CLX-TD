// Entry points and implementation for the CLX CHOP operator (`Clxchannels`).
//
// clx_receiver.h is included first so that on Windows <WinSock2.h> is pulled in
// before any <windows.h> the TouchDesigner SDK headers include.
#include "clx_receiver.h"

#include "clx_chop.h"

#include <cassert>
#include <string>

// Channel names, in the order execute() writes them: the mixer controls, then
// the same fields for each of the four decks.
static const char* const kControlNames[] = {"upfader_a", "upfader_b", "crossfader"};
static const char* const kDeckFields[] = {"velocity", "position", "position2", "normpos", "bpm", "length",
                                          "eqlow", "eqmid", "eqhigh", "number", "beat"};
static const int kDeckFieldCount = sizeof(kDeckFields) / sizeof(kDeckFields[0]);

extern "C" {

DLLEXPORT void FillCHOPPluginInfo(CHOP_PluginInfo* info) {
    info->apiVersion = CHOPCPlusPlusAPIVersion;
    info->customOPInfo.opType->setString("Clxchannels");
    info->customOPInfo.opLabel->setString("CLX Channels");
    info->customOPInfo.authorName->setString("Clockworks");
    info->customOPInfo.authorEmail->setString("support@clockworks.live");
}

DLLEXPORT CHOP_CPlusPlusBase* CreateCHOPInstance(const OP_NodeInfo* info) {
    return new ClxChannels(info);
}

DLLEXPORT void DestroyCHOPInstance(CHOP_CPlusPlusBase* instance) {
    delete (ClxChannels*)instance;
}
}

ClxChannels::ClxChannels(const OP_NodeInfo* info) {}

ClxChannels::~ClxChannels() {}

void ClxChannels::getGeneralInfo(CHOP_GeneralInfo* ginfo, const OP_Inputs* inputs, void* reserved) {
    ginfo->cookEveryFrame = true;
}

bool ClxChannels::getOutputInfo(CHOP_OutputInfo* info, const OP_Inputs* inputs, void* reserved) {
    info->numChannels = 3 + kDeckFieldCount * 4;
    info->numSamples = 1;
    return true;
}

void ClxChannels::getChannelName(int32_t index, OP_String* name, const OP_Inputs* inputs, void* reserved) {
    if (index < 3) {
        name->setString(kControlNames[index]);
        return;
    }
    int deck = (index - 3) / kDeckFieldCount + 1;
    int field = (index - 3) % kDeckFieldCount;
    std::string channel = "deck" + std::to_string(deck) + "_" + kDeckFields[field];
    name->setString(channel.c_str());
}

void ClxChannels::execute(CHOP_Output* outputs, const OP_Inputs* inputs, void* reserved) {
    const OP_DATInput* datInput = inputs->getParDAT("Clxdat");
    if (!datInput)
        return;
    auto instance = static_cast<ClxReceiver*>(datInput->customOP->instance);
    if (!instance)
        return;
    if (!instance->isConnected())
        return;

    auto control = instance->getControl();
    outputs->channels[0][0] = (float)control.upfader_a;
    outputs->channels[1][0] = (float)control.upfader_b;
    outputs->channels[2][0] = (float)control.crossfader;

    for (int i = 0; i < 4; i++) {
        auto deck = instance->getDeck(i + 1);
        outputs->channels[3 + (i * 11) + 0][0] = (float)deck.velocity;
        outputs->channels[3 + (i * 11) + 1][0] = (float)deck.position;
        outputs->channels[3 + (i * 11) + 2][0] = (float)deck.position2;
        outputs->channels[3 + (i * 11) + 3][0] = (float)deck.norm_position;
        outputs->channels[3 + (i * 11) + 4][0] = (float)deck.bpm;
        outputs->channels[3 + (i * 11) + 5][0] = (float)deck.length;
        outputs->channels[3 + (i * 11) + 6][0] = deck.eqlow;
        outputs->channels[3 + (i * 11) + 7][0] = deck.eqmid;
        outputs->channels[3 + (i * 11) + 8][0] = deck.eqhigh;
        outputs->channels[3 + (i * 11) + 9][0] = (float)deck.deck;
        outputs->channels[3 + (i * 11) + 10][0] = (float)deck.beat;
    }
}

void ClxChannels::setupParameters(OP_ParameterManager* manager, void* reserved1) {
    {
        OP_StringParameter sp;
        sp.name = "Clxdat";
        sp.label = "CLX DAT";
        sp.defaultValue = "";
        OP_ParAppendResult res = manager->appendDAT(sp);
        assert(res == OP_ParAppendResult::Success);
    }
}
