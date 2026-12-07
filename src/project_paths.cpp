#include "project_paths.h"

#ifndef PROJECT_ROOT
#define PROJECT_ROOT "../.."
#endif

std::string ProjectPaths::Resolve(const std::string& relativePath)
{
    return std::string(PROJECT_ROOT) + "/" + relativePath;
}
