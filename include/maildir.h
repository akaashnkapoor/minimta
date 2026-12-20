#ifndef MINIMTA_MAILDIR_H
#define MINIMTA_MAILDIR_H

#include "smtp.h"

bool deliverToMaildir(const std::string &message);
#endif