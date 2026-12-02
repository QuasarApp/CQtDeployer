#include "templateinfo.h"
#include "Core/quasarapp.h"

QString TemplateInfo::InstallDeirQIFW() const {
    return QuasarAppUtils::Params::getArg("installDirQIFW", "@HomeDir@");
}
