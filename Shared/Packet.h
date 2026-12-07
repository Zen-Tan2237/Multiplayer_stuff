#pragma once

#include <string>
#include <vector>

namespace Packet {
	constexpr char HEADER = '<';
	constexpr char TRAILER = '>';
	constexpr char DELIMITER = '|';

	// Encode certain chars to prevent them from being misinterpreted as packet delimiters.
	inline std::string Encode(const std::string& input) {
		std::string result;

		for (char c : input) {
			switch (c) {
			case '%': result += "%25"; break;
			case '<': result += "%3C"; break;
			case '>': result += "%3E"; break;
			case '|': result += "%7C"; break;
			default: result += c; break;
			}
		}

		return result;
	}

	// Decode the encoded chars back to their original form.
	inline std::string Decode(const std::string& input) {
		std::string result;

		for (size_t i = 0; i < input.length(); ++i) {
			if (input[i] == '%' && i + 2 < input.size()) {
				std::string code = input.substr(i, 3);
				if (code == "%25") { result += '%'; i += 2; }
				else if (code == "%3C") { result += '<'; i += 2; }
				else if (code == "%3E") { result += '>'; i += 2; }
				else if (code == "%7C") { result += '|'; i += 2; }
				else { result += input[i]; continue; }
				i += 2; // Skip the next two characters since they are part of the encoded sequence
			}
			else {
				result += input[i];
			}
		}
		return result;
	}

	// Create a packet with the specified type and arguments.
	inline std::string Create(const std::string& type, const std::vector<std::string>& args = {}) {
		std::string packet = HEADER + type;

		// Append each argument to the packet, separated by the delimiter.
		for (const auto& arg : args) {
			packet += DELIMITER + Encode(arg);
		}

		packet += TRAILER;

		return packet;
	}

	// Extract a packet from the buffer. Returns true if a complete packet was extracted, false otherwise.
	inline bool Extract(std::string& buffer, std::string& packet) {
		size_t start = buffer.find(HEADER);

		if (start == std::string::npos) {
			buffer.clear(); // Clear the buffer if no header is found
			return false; // No header found
		}

		// Discard data before the header
		buffer.erase(0, start);

		size_t end = buffer.find(TRAILER, start);

		// Wait for the remaining data if the trailer is not found
		if (end == std::string::npos) {
			return false; // Trailer not found, wait for more data
		}

		packet = buffer.substr(start + 1, end - start - 1); // Extract the packet content

		buffer.erase(0, end + 1); // Remove the processed packet from the buffer

		return true;
	}

	// Parse a packet into its type and arguments.
	inline std::vector<std::string> Parse(const std::string& packet) {
		std::vector<std::string> fields;
		std::string field;

		for (char c : packet) {
			if (c == DELIMITER) {
				fields.push_back(Decode(field));
				field.clear();
			} 
			else {
				field += c;
			}
		}
		fields.push_back(Decode(field));
		return fields;
	}


}