#ifndef MINIMTA_SMTP_H
#define MINIMTA_SMTP_H

#include <vector>
#include <string>
#include <string_view>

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
};

void resetTransaction(Session& session);
Command parseCommand(const std::string& verb);
constexpr std::string_view trim_view(std::string_view sv);
std::string handleCommand(Session &s, const std::string& line);

#endif