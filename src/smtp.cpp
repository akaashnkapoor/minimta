#include "smtp.h"
#include "net_io.h"
#include "maildir.h"

#include <iostream>
#include <string_view>

namespace {

	constexpr size_t MAX_MESSAGE = 10 * 1024 * 1024;

	void convertToUpperCase (std::string &str)
	{
		//Converts command to uppercase
		for(char &c : str)
		{
			c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
		}
	}

	constexpr std::string_view trim_view(std::string_view sv)
	{
		constexpr std::string_view whitespace = " \t\n\r\f\v";
		const auto first = sv.find_first_not_of(whitespace);
		if(first == std::string_view::npos)
		{
			return {};
		}
		sv.remove_prefix(first);

		const auto last = sv.find_last_not_of(whitespace);
		sv.remove_suffix(sv.size() - last - 1);

		return sv;
	}

	void resetTransaction(Session& session)
	{
		session.message = "";
		session.sender = "";
		session.recipients.clear();
		session.tooLarge = false;
	}

	bool extractAddress(const std::string& args, const std::string& prefix, std::string& address)
	{
		std::string prefixCpy =  args.substr(0,prefix.size());
		convertToUpperCase(prefixCpy);

		// Check to see if valid prefix
		if(prefixCpy != prefix)
		{
			std::cout << "Prefix mismatch: expected: " << prefix << " got: " << prefixCpy << std::endl;
			return false;
		}
		
		std::string_view afterPrefix = std::string_view(args).substr(prefix.size());
		afterPrefix = trim_view(afterPrefix);
		if(afterPrefix.empty() || afterPrefix.front() != '<')
		{
			return false;
		}

		size_t pos = afterPrefix.find(">");
		//Check to see if formatting for address is right. 
		if(	pos == std::string_view::npos)
		{
			std::cout << "Invalid Address format" << std::endl;
			return false;
		}

		std::string_view addr = afterPrefix.substr(1, pos -1 );
		if(addr.find('<') != std::string_view::npos)
		{
			std::cout << "Invalid Address format" << std::endl;
			return false;
		}
		address.assign(addr);

		return true;
	}

	std::string handleGreeting(Session &s, const std::string &args)
	{
		if(args.empty())
		{
			return "501 Syntax error in parameters or arguments";
		}
		resetTransaction(s);
		s.state = State::GREETED;
		return "250 minimta";
	}

	std::string handleData(Session &s)
	{
		if(s.state != State::RCPT)
		{
			return "503 Bad sequence of commands.";
		}
		s.state = State::DATA;
		return "354 End data with <CR><LF>.<CR><LF>";
	}

	std::string handleDataLine(Session &s, const std::string &line)
	{
		if (line == ".")
		{
			if(!deliverToMaildir(s.message))
			{
				return "451 Internal Error";
			}
			
			std::string reply_message;
			if(s.tooLarge)
			{
				reply_message = "552 Message size exceeds limit";
			} 
			else
			{
				// Log contents of the session
				std::cout << "Sender: " << s.sender << std::endl;
				std::cout << "Recipients: ";
				for(const std::string& rec : s.recipients)
					std::cout << rec << " ";
				std::cout << std::endl;
				std::cout << "Message: " << s.message << std::endl;
				reply_message = "250 OK";
			}

			// Reset the transaction
			resetTransaction(s);
			s.state = State::GREETED;
			return reply_message;
		}

		//No point to send the line if the message length is too long. 
		if (s.tooLarge)
		{
			return "";
		}

		std::string_view dataLine(line);
		if(!dataLine.empty() && dataLine.front() == '.')
		{
			dataLine.remove_prefix(1);
		}

		//The session message is too long, but still continue. 
		if(dataLine.size() + CRLF.size() + s.message.size() > MAX_MESSAGE)
		{
			s.tooLarge = true;
			return "";
		}

		s.message.append(dataLine);
		s.message.append(CRLF);
		return "";
	}

	std::string handleMail(Session &s, const std::string &args)
	{
		switch(s.state)
		{
			case(State::CONNECTED):
				return "503 Bad sequence of commands.";
			case(State::MAIL):
			case(State::RCPT):
			case (State::DATA):
				return "503 Bad sequence of commands.";
			case(State::GREETED):
			{
				std::string address;
				if(!extractAddress(args,"FROM:", address))
				{
					return "501 Syntax: MAIL FROM:<address>";
				}
				s.sender = address;
				s.state = State::MAIL;
				return "250 OK";
			}
		}  
		return "451 Internal Error";
	}

	std::string handleRcpt(Session &s, const std::string &args)
	{
		if(s.state != State::MAIL && s.state != State::RCPT) 
		{
			return "503 Bad sequence of commands.";
		}

		std::string address;
		if(!extractAddress(args,"TO:", address) || address.empty())
		{
			return "501 Syntax: RCPT TO:<address>";
		}
		s.state = State::RCPT;
		s.recipients.push_back(address);
		return "250 OK";
	}

	std::string handleRset(Session &s)
	{
		resetTransaction(s);
		if(s.state != State::CONNECTED) 
		{
			s.state = State::GREETED;
		}
		return "250 OK";
	}

	Command parseCommand(const std::string& verb)
	{
		if(verb == "EHLO") return Command::Ehlo;
		if(verb == "HELO") return Command::Helo;
		if(verb == "NOOP") return Command::Noop;
		if(verb == "QUIT") return Command::Quit;
		if(verb == "RSET") return Command::Rset;
		if(verb == "MAIL") return Command::Mail;
		if(verb == "RCPT") return Command::Rcpt;
		if(verb == "DATA") return Command::Data;
		return Command::Unknown;
	}

	
}

std::string handleCommand(Session &s, const std::string& line)
{
	std::string verb;
	std::string args;

	if(s.state == State::DATA)
	{
		return handleDataLine(s, line);
	}

	if(line.find('\0') != std::string::npos)
	{
		return "500 Command not recognized";
	}

	//Finds if single/double verb command
	size_t pos = line.find(' ');
	if( pos != std::string::npos)
	{
		verb = line.substr(0,pos);
		args = line.substr(pos+1);
		args = trim_view(args);
	}
	else
	{
		verb = line;
	}
    convertToUpperCase(verb);

	//Return the appropriate output to send. 
	switch(parseCommand(verb))
	{
		case(Command::Ehlo):
		case(Command::Helo):    return handleGreeting(s, args);
		case(Command::Rset):    return handleRset(s);
		case(Command::Mail):    return handleMail(s, args);
		case(Command::Rcpt):    return handleRcpt(s, args);
		case(Command::Data):    return handleData(s);
        case(Command::Noop):    return "250 OK";
		case(Command::Quit):    s.quit = true; return "221 Bye";
		case(Command::Unknown): return "500 Command not recognized";
	}

	return "451 Internal Error";
}