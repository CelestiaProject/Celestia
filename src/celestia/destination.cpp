// destination.cpp
//
// Copyright (C) 2001, Chris Laurel <claurel@shatters.net>
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "destination.h"

#include <optional>

#include <celastro/astro.h>
#include <celutil/associativearray.h>
#include <celutil/logger.h>
#include <celutil/parser.h>
#include <celutil/stringutils.h>
#include <celutil/tokenizer.h>

using celestia::util::GetLogger;

namespace astro = celestia::astro;
namespace util = celestia::util;

namespace
{

std::optional<double>
convertDistance(double distance, const util::AssociativeArray& destParams)
{
    // Convert distance to goto distance of kilometers
    // User default unit of distance is the light year
    if (const std::string* distanceUnits = destParams.getString("DistanceUnits"); distanceUnits != nullptr)
    {
        if (compareIgnoringCase(*distanceUnits, "ly") == 0)
            return astro::lightYearsToKilometers(distance);

        if (compareIgnoringCase(*distanceUnits, "au") == 0)
            return astro::AUtoKilometers(distance);

        if (compareIgnoringCase(*distanceUnits, "km") == 0)
            return distance;

        GetLogger()->warn("Skipping destination with unknown distance unit\n");
        return std::nullopt;
    }

    return astro::lightYearsToKilometers(distance);
}

}

std::unique_ptr<DestinationList>
ReadDestinationList(std::istream& in)
{
    util::Tokenizer tokenizer(in);
    util::Parser parser(&tokenizer);
    auto destinations = std::make_unique<DestinationList>();

    while (tokenizer.nextToken() != util::TokenType::End)
    {
        if (tokenizer.getTokenType() != util::TokenType::BeginGroup)
        {
            GetLogger()->error("Error parsing destinations file.\n");
            return nullptr;
        }
        tokenizer.pushBack();

        const util::Value destValue = parser.readValue();
        const util::AssociativeArray* destParams = destValue.getHash();
        if (destParams == nullptr)
        {
            GetLogger()->error("Error parsing destination.\n");
            return nullptr;
        }

        Destination& dest = destinations->emplace_back();
        if (const std::string* destName = destParams->getString("Name"); destName)
        {
            dest.name = *destName;
        }
        else
        {
            GetLogger()->warn("Skipping unnamed destination\n");
            destinations->pop_back();
            continue;
        }

        if (const std::string* target = destParams->getString("Target"); target)
        {
            dest.target = *target;
        }
        else
        {
            GetLogger()->warn("Skipping destination without target\n");
            destinations->pop_back();
            continue;
        }

        if (const std::string* description = destParams->getString("Description"); description)
            dest.description = *description;

        auto distance = destParams->getNumber<double>("Distance");
        if (!distance.has_value())
            continue;

        if (auto convertedDistance = convertDistance(*distance, *destParams); convertedDistance.has_value())
            dest.distance = *convertedDistance;
        else
            destinations->pop_back();
    }

    return destinations;
}
