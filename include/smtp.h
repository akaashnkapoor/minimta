#ifndef MINIMTA_SMTP_H
#define MINIMTA_SMTP_H

#include <vector>
#include <string>


inline const int MAX_MESSAGE = 10 * 1024 * 1024;

enum class State{
	CONNECTED,
	GREETED,
	MAIL,
	RCPT,
	DATA
};

enum class Command{
	Ehlo,
	Helo,
	Noop,
	Quit,
	Rset,
	Mail,
	Rcpt,
	Data,
	Unknown
};

struct Session {
	State state = State::CONNECTED;
	std::string sender;
	std::vector<std::string> recipients;
	std::string message;
	bool quit = false;
	bool tooLarge = false;
};

std::string handleCommand(Session &s, const std::string& line);

#endif