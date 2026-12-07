// Entry points and implementation for the CLX Waveform TOP (`Clxwaveform`).
//
// clx_receiver.h is included first so that on Windows <WinSock2.h> is pulled in
// before any <windows.h> the TouchDesigner SDK headers include.
#include "clx_receiver.h"

#include "clx_top.h"

#include <algorithm>
#include <cassert>
#include <cstring>

namespace {

const int kMaxWidth = 16384;
const int kMaxHeight = 8192;

}  // namespace

extern "C" {

DLLEXPORT void FillTOPPluginInfo(TOP_PluginInfo* info) {
    info->apiVersion = TOPCPlusPlusAPIVersion;
    // The pixels are drawn on the CPU and TouchDesigner uploads them.
    info->executeMode = TOP_ExecuteMode::CPUMem;
    info->customOPInfo.opType->setString("Clxwaveform");
    info->customOPInfo.opLabel->setString("CLX Waveform");
    info->customOPInfo.opIcon->setString("CLX");
    info->customOPInfo.authorName->setString("Clockworks");
    info->customOPInfo.authorEmail->setString("support@clockworks.live");
    info->customOPInfo.minInputs = 0;
    info->customOPInfo.maxInputs = 0;
}

DLLEXPORT TOP_CPlusPlusBase* CreateTOPInstance(const OP_NodeInfo* info, TOP_Context* context) {
    return new ClxWaveformTop(info, context);
}

DLLEXPORT void DestroyTOPInstance(TOP_CPlusPlusBase* instance, TOP_Context* context) {
    delete (ClxWaveformTop*)instance;
}
}

ClxWaveformTop::ClxWaveformTop(const OP_NodeInfo* info, TOP_Context* context) : m_context(context) {}

ClxWaveformTop::~ClxWaveformTop() {}

void ClxWaveformTop::getGeneralInfo(TOP_GeneralInfo* ginfo, const OP_Inputs* inputs, void* reserved) {
    // Waveforms arrive whenever the sender answers, so look every frame the
    // output is in use. Cooks with nothing new upload nothing.
    ginfo->cookEveryFrameIfAsked = true;
}

void ClxWaveformTop::execute(TOP_Output* output, const OP_Inputs* inputs, void* reserved) {
    Settings settings;
    settings.output = inputs->getParInt("Output");
    settings.width = std::min(std::max(inputs->getParInt("Width"), 1), kMaxWidth);
    settings.height = settings.output == 0 ? std::min(std::max(inputs->getParInt("Height"), 1), kMaxHeight) : 2;
    settings.useColors = inputs->getParInt("Usecolors") != 0;
    for (int i = 0; i < 3; i++) settings.color[i] = (float)inputs->getParDouble("Color", i);
    int deck = std::min(std::max(inputs->getParInt("Deck"), 1), 4);

    inputs->enablePar("Height", settings.output == 0);

    // The CLX DAT owns the connection; this only reads what it received.
    ClxReceiver* receiver = nullptr;
    const OP_DATInput* dat = inputs->getParDAT("Clxdat");
    if (dat && dat->customOP && dat->customOP->opType && strcmp(dat->customOP->opType, "Clx") == 0) {
        receiver = static_cast<ClxReceiver*>(dat->customOP->instance);
    }

    uint64_t version = 0;
    if (!receiver) {
        m_warning = "Set CLX DAT to a CLX DAT";
    } else if (!receiver->isConnected()) {
        m_warning = "The CLX DAT isn't connected: pulse its Reconnect";
    } else {
        m_warning.clear();
        version = receiver->getWaveformVersion(deck);
    }

    bool changed = receiver != m_receiver || deck != m_deck || version != m_version;
    if (changed) {
        m_receiver = receiver;
        m_deck = deck;
        m_version = version;
        m_hash = receiver ? receiver->getTrackHash(deck) : std::string();
        m_hasWaveform = receiver && receiver->getWaveform(deck, m_waveform);
        if (!m_hasWaveform) m_waveform = clx::Waveform();
    }
    if (m_warning.empty() && !m_hash.empty() && !m_hasWaveform) {
        m_warning = "Waiting for this track's waveform from the sender";
    }

    if (m_uploaded && !changed && settings == m_settings) return;
    upload(output, settings);
    m_settings = settings;
    m_uploaded = true;
}

void ClxWaveformTop::upload(TOP_Output* output, const Settings& settings) {
    TOP_UploadInfo info;
    info.textureDesc.texDim = OP_TexDim::e2D;
    info.textureDesc.width = (uint32_t)settings.width;
    info.textureDesc.height = (uint32_t)settings.height;
    info.firstPixel = TOP_FirstPixel::BottomLeft;

    // With no waveform the clx functions return a transparent / zero image of
    // the same size, so what's downstream keeps its resolution.
    if (settings.output == 0) {
        info.textureDesc.pixelFormat = OP_PixelFormat::RGBA8Fixed;
        std::vector<uint8_t> pixels =
            clx::drawImage(m_waveform, settings.width, settings.height, settings.useColors, settings.color);
        OP_SmartRef<TOP_Buffer> buf = m_context->createOutputBuffer(pixels.size(), TOP_BufferFlags::None, nullptr);
        if (!buf) return;
        std::memcpy(buf->data, pixels.data(), pixels.size());
        output->uploadBuffer(&buf, info, nullptr);
    } else {
        info.textureDesc.pixelFormat = OP_PixelFormat::RGBA32Float;
        std::vector<float> texels = clx::peakData(m_waveform, settings.width, settings.useColors, settings.color);
        size_t bytes = texels.size() * sizeof(float);
        OP_SmartRef<TOP_Buffer> buf = m_context->createOutputBuffer(bytes, TOP_BufferFlags::None, nullptr);
        if (!buf) return;
        std::memcpy(buf->data, texels.data(), bytes);
        output->uploadBuffer(&buf, info, nullptr);
    }
}

int32_t ClxWaveformTop::getNumInfoCHOPChans(void* reserved) {
    return 4;
}

void ClxWaveformTop::getInfoCHOPChan(int32_t index, OP_InfoCHOPChan* chan, void* reserved) {
    switch (index) {
        case 0:
            chan->name->setString("has_waveform");
            chan->value = m_hasWaveform ? 1.0f : 0.0f;
            break;
        case 1:
            chan->name->setString("length");  // waveform pixels
            chan->value = (float)m_waveform.length;
            break;
        case 2:
            chan->name->setString("duration");  // seconds
            chan->value = (float)m_waveform.duration();
            break;
        case 3:
            chan->name->setString("colored");
            chan->value = m_waveform.colors.empty() ? 0.0f : 1.0f;
            break;
    }
}

void ClxWaveformTop::getWarningString(OP_String* warning, void* reserved) {
    warning->setString(m_warning.c_str());
}

void ClxWaveformTop::getInfoPopupString(OP_String* info, void* reserved) {
    std::string text = "Deck " + std::to_string(m_deck) + "\n";
    text += m_hash.empty() ? "No track" : "Track hash " + m_hash;
    if (m_hasWaveform) {
        text += "\n" + std::to_string(m_waveform.length) + " waveform pixels, " +
                std::to_string((int)m_waveform.duration()) + " s";
    }
    info->setString(text.c_str());
}

void ClxWaveformTop::setupParameters(OP_ParameterManager* manager, void* reserved) {
    {
        OP_StringParameter sp;
        sp.name = "Clxdat";
        sp.label = "CLX DAT";
        sp.defaultValue = "";
        OP_ParAppendResult res = manager->appendDAT(sp);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Deck";
        np.label = "Deck";
        np.defaultValues[0] = 1;
        np.minSliders[0] = np.minValues[0] = 1;
        np.maxSliders[0] = np.maxValues[0] = 4;
        np.clampMins[0] = np.clampMaxes[0] = true;
        OP_ParAppendResult res = manager->appendInt(np);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_StringParameter sp;
        sp.name = "Output";
        sp.label = "Output";
        sp.defaultValue = "Image";
        const char* names[] = {"Image", "Peaks"};
        const char* labels[] = {"Image", "Peak Data"};
        OP_ParAppendResult res = manager->appendMenu(sp, 2, names, labels);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Width";
        np.label = "Width";
        np.defaultValues[0] = 2048;
        np.minSliders[0] = np.minValues[0] = 1;
        np.maxSliders[0] = 4096;
        np.maxValues[0] = kMaxWidth;
        np.clampMins[0] = np.clampMaxes[0] = true;
        OP_ParAppendResult res = manager->appendInt(np);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Height";
        np.label = "Height";
        np.defaultValues[0] = 256;
        np.minSliders[0] = np.minValues[0] = 1;
        np.maxSliders[0] = 1024;
        np.maxValues[0] = kMaxHeight;
        np.clampMins[0] = np.clampMaxes[0] = true;
        OP_ParAppendResult res = manager->appendInt(np);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Usecolors";
        np.label = "Use Track Colours";
        np.defaultValues[0] = 1;
        OP_ParAppendResult res = manager->appendToggle(np);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Color";
        np.label = "Colour";
        for (int i = 0; i < 3; i++) {
            np.defaultValues[i] = 1.0;
            np.minSliders[i] = 0.0;
            np.maxSliders[i] = 1.0;
        }
        OP_ParAppendResult res = manager->appendRGB(np);
        assert(res == OP_ParAppendResult::Success);
    }
    {
        OP_NumericParameter np;
        np.name = "Request";
        np.label = "Request Waveform";
        OP_ParAppendResult res = manager->appendPulse(np);
        assert(res == OP_ParAppendResult::Success);
    }
}

void ClxWaveformTop::pulsePressed(const char* name, void* reserved) {
    if (strcmp(name, "Request") == 0 && m_receiver) {
        m_receiver->requestWaveform(m_deck);
    }
}
