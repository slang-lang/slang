#!/usr/bin/env slang

public void Main(int argc = 0, string args = "") {
	print("putenv Test");

	assert( putenv("SLANG_PUTENV=a value that is too long to be stored inside of the string object") == 0 );
	assert( putenv("SLANG_PUTENV_OTHER=another value that is too long to be stored inside of the string object") == 0 );
	assert( getenv("SLANG_PUTENV") == "a value that is too long to be stored inside of the string object" );
	assert( getenv("SLANG_PUTENV_OTHER") == "another value that is too long to be stored inside of the string object" );

	// overwrite an existing value, everything after the first '=' belongs to the value
	assert( putenv("SLANG_PUTENV=foo=bar") == 0 );
	assert( getenv("SLANG_PUTENV") == "foo=bar" );

	// without '=' the variable gets removed
	assert( putenv("SLANG_PUTENV") == 0 );
	assert( getenv("SLANG_PUTENV") == "" );
}
