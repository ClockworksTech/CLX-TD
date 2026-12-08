// CLX Channels — the CHOP operator (`Clxchannels`).
//
// Reads a CLX DAT (the ClxReceiver instance) referenced by the "Clxdat"
// parameter and emits the control + per-deck values as CHOP channels.
#pragma once

#include "TouchDesigner/CHOP_CPlusPlusBase.h"

using namespace TD;

class ClxChannels : public CHOP_CPlusPlusBase {
public:
    explicit ClxChannels(const OP_NodeInfo* info);
    virtual ~ClxChannels();

    virtual void getGeneralInfo(CHOP_GeneralInfo*, const OP_Inputs* inputs, void* reserved1) override;
    virtual bool getOutputInfo(CHOP_OutputInfo*, const OP_Inputs* inputs, void* reserved1) override;
    virtual void getChannelName(int32_t index, OP_String* name, const OP_Inputs* inputs, void* reserved1) override;
    virtual void execute(CHOP_Output* outputs, const OP_Inputs* inputs, void* reserved1) override;
    virtual void setupParameters(OP_ParameterManager* manager, void* reserved1) override;
};
