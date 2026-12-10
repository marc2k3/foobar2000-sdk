#include "pfc-lite.h"
#include "pathUtils.h"

static_assert(L'Ö' == 0xD6, "Compile as Unicode!!!");

namespace pfc { namespace io { namespace path {

#ifdef _WINDOWS
#define KPathSeparators "\\/|"
#else
#define KPathSeparators "/"
#endif

string getFileName(string path) {
	t_size split = path.lastIndexOfAnyChar(KPathSeparators);
	if (split == SIZE_MAX) return path;
	else return path.subString(split+1);
}
string getFileNameWithoutExtension(string path) {
	string fn = getFileName(path);
	t_size split = fn.lastIndexOf('.');
	if (split == SIZE_MAX) return fn;
	else return fn.subString(0,split);
}
string getFileExtension(string path) {
	string fn = getFileName(path);
	t_size split = fn.lastIndexOf('.');
	if (split == SIZE_MAX) return "";
	else return fn.subString(split);
}
string getDirectory(string filePath) {return getParent(filePath);}

string getParent(string filePath) {
	t_size split = filePath.lastIndexOfAnyChar(KPathSeparators);
	if (split == SIZE_MAX) return "";
#ifdef _WINDOWS
	if (split > 0 && getIllegalNameChars().contains(filePath[split-1])) {
		if (split + 1 < filePath.length()) return filePath.subString(0,split+1);
		else return "";
	}
#endif
	return filePath.subString(0,split);
}
string combine(string basePath,string fileName) {
	if (basePath.length() > 0) {
		if (!isSeparator(basePath.lastChar())) {
			basePath.add_byte( getDefaultSeparator() );
		}
		return basePath + fileName;
	} else {
		//todo?
		return fileName;
	}
}

bool isSeparator(char c) {
    return strchr(KPathSeparators, c) != nullptr;
}
string getSeparators() {
	return KPathSeparators;
}

const char * charReplaceDefault(char c) {
	switch (c) {
	case '*':
		return "x";
	case '\"':
		return "\'\'";
	case ':':
	case '/':
	case '\\':
		return "-";
	case '?':
		return "";
	default:
		return "_";
	}
}

const char * charReplaceModern(char c) {
	switch (c) {
	case '*':
		return reinterpret_cast<const char*>( u8"∗" );
	case '\"':
		return reinterpret_cast<const char*>( u8"''" );
	case ':':
		return reinterpret_cast<const char*>( u8"∶" );
	case '/':
		return reinterpret_cast<const char*>( u8"\u2215" );
	case '\\':
		return reinterpret_cast<const char*>( u8"⧵" );
	case '?':
		return reinterpret_cast<const char*>( u8"？" );
	case '<':
		return reinterpret_cast<const char*>( u8"˂" );
	case '>':
		return reinterpret_cast<const char*>( u8"˃" );
	case '|':
		return reinterpret_cast<const char*>( u8"∣" );
	default:
		return "_";
	}
}

string replaceIllegalPathChars(string fn, charReplace_t replaceIllegalChar) {
	string illegal = getIllegalNameChars();
	string separators = getSeparators();
	string_formatter output;
	for(t_size walk = 0; walk < fn.length(); ++walk) {
		const char c = fn[walk];
		if (separators.contains(c)) {
			output.add_byte(getDefaultSeparator());
		} else if (string::isNonTextChar(c) || illegal.contains(c)) {
			string replacement = replaceIllegalChar(c);
			if (replacement.containsAnyChar(illegal)) /*per-OS weirdness security*/ replacement = "_";
			output << replacement.ptr();
		} else {
			output.add_byte(c);
		}
	}
	return output.toString();
}

string replaceIllegalNameChars(string fn, bool allowWC, charReplace_t replaceIllegalChar) {
	const string illegal = getIllegalNameChars(allowWC);
	string_formatter output;
	for(t_size walk = 0; walk < fn.length(); ++walk) {
		const char c = fn[walk];
		if (string::isNonTextChar(c) || illegal.contains(c)) {
			string replacement = replaceIllegalChar(c);
			if (replacement.containsAnyChar(illegal)) /*per-OS weirdness security*/ replacement = "_";
			output << replacement.ptr();
		} else {
			output.add_byte(c);
		}
	}
	return output.toString();
}

bool isInsideDirectory(pfc::string directory, pfc::string inside) {
	//not very efficient
	string walk = inside;
	for(;;) {
		walk = getParent(walk);
		if (walk == "") return false;
		if (equals(directory,walk)) return true;
	}
}
bool isDirectoryRoot(string path) {
	return getParent(path).isEmpty();
}
//OS-dependant part starts here


char getDefaultSeparator() {
#ifdef _WINDOWS
	return '\\';
#else
    return '/';
#endif
}

#ifdef _WINDOWS
#define KIllegalNameCharsEx ":<>\""
#else
// Mac OS allows : in filenames but does funny things presenting them in Finder, so don't use it
#define KIllegalNameCharsEx ":"
#endif

#define KWildcardChars "*?"
 
#define KIllegalNameChars KPathSeparators KIllegalNameCharsEx KWildcardChars
#define KIllegalNameChars_noWC KPathSeparators KIllegalNameCharsEx

static string g_illegalNameChars ( KIllegalNameChars );
static string g_illegalNameChars_noWC ( KIllegalNameChars_noWC );

string getIllegalNameChars(bool allowWC) {
	return allowWC ? g_illegalNameChars_noWC : g_illegalNameChars;
}

#ifdef _WINDOWS
static const char * const specialIllegalNames[] = {
	"con", "aux", "lst", "prn", "nul", "eof", "inp", "out"
};
#endif // _WINDOWS

// Max length of a single path component, in filesystem-native units:
// Windows: UTF-16 code units; elsewhere: UTF-8 bytes (NAME_MAX)
#ifdef _WIN32
static constexpr size_t maxPathComponent = 255;
#else
static constexpr size_t maxPathComponent = NAME_MAX;
#endif

// Cost of one code point in filesystem-native units
static size_t nativeUnits( unsigned c, size_t utf8bytes ) {
#ifdef _WIN32
	std::ignore = utf8bytes;
	return c >= 0x10000 ? 2 : 1; // surrogate pair
#else
    std::ignore = c;
	return utf8bytes;
#endif
}

// Returns byte length of the longest UTF-8 prefix of str fitting in budget native units
static size_t truncateToUnits( const char * str, size_t limit, size_t * outUnits = nullptr ) {
	size_t bytes = 0, units = 0;
	for (;;) {
		unsigned c;
		const size_t d = pfc::utf8_decode_char( str + bytes, c );
		if ( d == 0 ) break;
		const size_t u = nativeUnits( c, d );
		if ( units + u > limit ) break;
		units += u; bytes += d;
	}
	if ( outUnits ) *outUnits = units;
	return bytes;
}

static size_t countUnits( const char * str ) {
	size_t units; truncateToUnits( str, SIZE_MAX, &units ); return units;
}

static string truncatePathComponent( string name, bool preserveExt ) {
	// UTF-8 byte count >= native unit count on every platform, so this early-out is safe
	if (name.length() <= maxPathComponent) return name;
	if (preserveExt) {
		const auto dot = name.lastIndexOf('.');
		if (dot != SIZE_MAX) {
			const size_t extUnits = countUnits( name.c_str() + dot );
			if (extUnits < maxPathComponent) {
				const size_t lim = truncateToUnits( name.c_str(), maxPathComponent - extUnits );
				if (lim < dot) {
					return name.subString(0, lim) + name.subString(dot);
				}
			}
		}
	}

	return name.subString(0, truncateToUnits( name.c_str(), maxPathComponent ));
}

static string trailingSanity(string name, bool preserveExt, const char * lstIllegal) {

	const auto isIllegalTrailingChar = [lstIllegal](char c) {
		return strchr(lstIllegal, c) != nullptr;
	};

	t_size end = name.length();
	if (preserveExt) {
		size_t offset = pfc::string_find_last(name.c_str(), '.');
		if (offset < end) end = offset;
	}
	const size_t endEx = end;
	while (end > 0) {
		if (!isIllegalTrailingChar(name[end - 1])) break;
		--end;
	}
	t_size begin = 0;
	while (begin < end) {
		if (!isIllegalTrailingChar(name[begin])) break;
		++begin;
	}
	if (end < endEx || begin > 0) {
		name = name.subString(begin, end - begin) + name.subString(endEx);
	}
	return name;
}
string validateFileName(string name, bool allowWC, bool preserveExt, charReplace_t replaceIllegalChar) {
	if (!allowWC) { // special fix for filenames that consist only of question marks
		size_t end = name.length();
		if (preserveExt) {
			size_t offset = pfc::string_find_last(name.c_str(), '.');
			if (offset < end) end = offset;
		}
		bool unnamed = true;
		for (size_t walk = 0; walk < end; ++walk) {
			if (name[walk] != '?') unnamed = false;
		}
		if (unnamed) {
			name = string("[unnamed]") + name.subString(end);
		}
	}
	
	// Trailing sanity AFTER replaceIllegalNameChars
	// replaceIllegalNameChars may remove chars exposing illegal prefix/suffix chars
	name = replaceIllegalNameChars(name, allowWC, replaceIllegalChar);
	if (name.length() > 0 && !allowWC) {
		const char* lstIllegal = preserveExt ? "" : " .";
		name = trailingSanity(name, preserveExt, lstIllegal);
	}

	name = truncatePathComponent(name, preserveExt);
	
#ifdef _WINDOWS
	for( auto p : specialIllegalNames ) {
		if (pfc::stringEqualsI_ascii( name.c_str(), p ) ) {
			name += "-";
			break;
		}
	}
#endif

    
    // 2026 note
    // Attempted to perform unicodeNormalizeC / unicodeNormalizeD here to deal with macOS issues
    // However it caused more bugs in other contexts, made FTP server deny creation of files even if underlying filesystem was OK with them
    // Moved this stuff to a different level for now
    
	if (name.isEmpty()) name = "_";
	return name;
}

}}} // namespaces
