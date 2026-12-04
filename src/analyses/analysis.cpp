///////////////////////////////////////////////////////////////////////////////
// Name:        analysis.cpp
// Author:      Blake Madden
// Copyright:   (c) 2005-2026 Blake Madden
// License:     3-Clause BSD license
// SPDX-License-Identifier: BSD-3-Clause
///////////////////////////////////////////////////////////////////////////////

#include "analysis.h"
#include "comparemeans.h"
#include "crosstabulation.h"
#include "descriptivestatistics.h"
#include "frequencies.h"

namespace Wisteria::Analyses
    {
    //-------------------------------------------
    std::unique_ptr<Analysis> Analysis::Create(const wxString& typeName)
        {
        if (typeName.CmpNoCase(DescriptiveStatistics::GetTypeNameStatic()) == 0)
            {
            return std::make_unique<DescriptiveStatistics>();
            }
        if (typeName.CmpNoCase(Frequencies::GetTypeNameStatic()) == 0)
            {
            return std::make_unique<Frequencies>();
            }
        if (typeName.CmpNoCase(CrossTabulation::GetTypeNameStatic()) == 0)
            {
            return std::make_unique<CrossTabulation>();
            }
        if (typeName.CmpNoCase(CompareMeans::GetTypeNameStatic()) == 0)
            {
            return std::make_unique<CompareMeans>();
            }
        return nullptr;
        }
    } // namespace Wisteria::Analyses
