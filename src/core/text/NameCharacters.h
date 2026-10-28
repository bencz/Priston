#pragma once

// Character and clan names: ASCII letters, digits and ( ) [ ] _ -.
// Returns the index of the first other byte, or -1 when the name is valid.
inline int FirstInvalidNameCharacter(const char *name)
{
	for (int index = 0; name[index]; ++index)
	{
		const unsigned char c = static_cast<unsigned char>(name[index]);
		const bool allowed = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			c == '(' || c == ')' || c == '[' || c == ']' || c == '_' || c == '-';
		if (!allowed) return index;
	}
	return -1;
}
