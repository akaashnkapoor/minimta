#include "maildir.h"
#include <iostream>
#include <fstream>
#include <cstdio>
#include <cerrno>
#include <cstring>
#include <sstream>
#include <atomic>
#include <unistd.h>
#include <limits.h>
#include <ctime>

namespace {
    std::atomic<unsigned long> unique_counter  = 0;

    std::string getHostName()
    {
        char hostname[HOST_NAME_MAX + 1];
        hostname[HOST_NAME_MAX] = '\0';
        if(gethostname(hostname, sizeof(hostname)) == 0)
        {
            return std::string(hostname);
        }
        return "unknown";
    }

    std::string uniqueFilename(unsigned long counter)
    {
        std::ostringstream ss;
        ss << std::time(nullptr) << "." << getpid() << "_" << counter << "." <<  getHostName();
        return ss.str();
    }
}

bool deliverToMaildir(const std::string &message)
{
    const std::string fileName = uniqueFilename(unique_counter.fetch_add(1));
    const std::string tmpPath = "maildir/tmp/" + fileName;
    const std::string newPath = "maildir/new/" + fileName;

    std::ofstream mailDirFile(tmpPath, std::ios::binary);

    if(!mailDirFile.is_open())
    {
        std::cerr << "Error, Could not open the file for writing: " << std::strerror(errno) << std::endl;
        return false;
    }

    mailDirFile << message;

    mailDirFile.close();

    if(!mailDirFile)
    {
        std::cerr << "Failed to write to file: " << std::strerror(errno) << std::endl;
        std::remove(tmpPath.c_str());
        return false;
    }

    if(std::rename(tmpPath.c_str(), newPath.c_str()))
    {
        std::cerr << "Could not rename the file: " << std::strerror(errno) << std::endl;
        std::remove(tmpPath.c_str());
        return false;
    }

    return true;
}
