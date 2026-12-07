// destination.h
//
// Copyright (C) 2001, Chris Laurel <claurel@shatters.net>
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

#include <celutil/classops.h>

struct Destination : private celestia::util::NoCopy
{
    std::string name;
    std::string target;
    std::string description;
    double distance{ 0.0 };
};

using DestinationList = std::vector<Destination>;

std::unique_ptr<DestinationList> ReadDestinationList(std::istream&);
