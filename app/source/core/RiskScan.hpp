#pragma once
#include "core/ByteSource.hpp"

#include <cstdint>

namespace core
{
    enum Risk : uint8_t { kRiskPin = 1, kRiskLumaConfig = 2, kRiskLumaIni = 4, kRiskBoot = 8, kRiskNand = 16, kRiskWipe = 32, kRiskHidden = 64 };

    bool    scanRisks(ByteSource &source, uint8_t &risks);
}
