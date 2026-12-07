// CLX Waveform — the TOP operator (`Clxwaveform`).
//
// Reads a CLX DAT (the ClxReceiver instance) referenced by the "Clxdat"
// parameter and outputs the waveform of the track on one deck. Place one per
// deck. Two outputs:
//   Image  the waveform drawn in its track colours on a transparent background
//   Peaks  a width x 2 float texture for shaders: row 0 (min, max, 0, 1) in
//          -1..1, row 1 the colour (r, g, b, 1)
#pragma once

#include "TouchDesigner/TOP_CPlusPlusBase.h"

#include "clx_waveform.h"

#include <cstdint>
#include <string>

using namespace TD;

class ClxReceiver;

class ClxWaveformTop : public TOP_CPlusPlusBase {
public:
    ClxWaveformTop(const OP_NodeInfo* info, TOP_Context* context);
    virtual ~ClxWaveformTop();

    virtual void getGeneralInfo(TOP_GeneralInfo*, const OP_Inputs*, void* reserved1) override;
    virtual void execute(TOP_Output*, const OP_Inputs*, void* reserved1) override;

    virtual int32_t getNumInfoCHOPChans(void* reserved1) override;
    virtual void getInfoCHOPChan(int32_t index, OP_InfoCHOPChan* chan, void* reserved1) override;
    virtual void getWarningString(OP_String* warning, void* reserved1) override;
    virtual void getInfoPopupString(OP_String* info, void* reserved1) override;

    virtual void setupParameters(OP_ParameterManager* manager, void* reserved1) override;
    virtual void pulsePressed(const char* name, void* reserved1) override;

private:
    struct Settings {
        int output = 0;  // 0 Image, 1 Peaks
        int width = 0;
        int height = 0;
        bool useColors = true;
        float color[3] = {1, 1, 1};

        bool operator==(const Settings& o) const {
            return output == o.output && width == o.width && height == o.height &&
                   useColors == o.useColors && color[0] == o.color[0] &&
                   color[1] == o.color[1] && color[2] == o.color[2];
        }
    };

    void upload(TOP_Output* output, const Settings& settings);

    TOP_Context* m_context;

    // What was last uploaded, so a cook with nothing new uploads nothing.
    ClxReceiver* m_receiver = nullptr;
    int m_deck = 0;
    uint64_t m_version = 0;
    bool m_uploaded = false;
    Settings m_settings;

    clx::Waveform m_waveform;
    bool m_hasWaveform = false;
    std::string m_hash;
    std::string m_warning;
};
