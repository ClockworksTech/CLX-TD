// Entry points for the CLX DAT operator (`Clx`).
//
// The DAT owns the UDP receiver and exposes the decoded stream as a table.
#include "clx_receiver.h"

extern "C" {

DLLEXPORT void FillDATPluginInfo(DAT_PluginInfo* info) {
    // Always set this to DATCPlusPlusAPIVersion.
    info->apiVersion = DATCPlusPlusAPIVersion;

    // opType is the unique name for this operator: a capital A-Z followed by
    // lower-case letters or digits.
    info->customOPInfo.opType->setString("Clx");
    // opLabel is the text shown in the OP Create Dialog.
    info->customOPInfo.opLabel->setString("CLX");

    info->customOPInfo.authorName->setString("Clockworks");
    info->customOPInfo.authorEmail->setString("support@clockworks.live");

    info->customOPInfo.minInputs = 0;
    info->customOPInfo.maxInputs = 0;
}

DLLEXPORT DAT_CPlusPlusBase* CreateDATInstance(const OP_NodeInfo* info) {
    return new ClxReceiver(info);
}

DLLEXPORT void DestroyDATInstance(DAT_CPlusPlusBase* instance) {
    delete (ClxReceiver*)instance;
}
}
