#!/usr/bin/env slang

// the last entry has an explicit value and no trailing semicolon
public enum Color { Red = 1, Green, Blue = 5 }

// the last entry has an implicit value and no trailing semicolon
public enum Size { Small = 1, Large }

// a trailing semicolon is allowed, too
public enum Shape { Circle, Square = 3; }

public void Main(int argc = 0, string args = "") {
	assert( int Color.Red == 1 );
	assert( int Color.Green == 2 );
	assert( int Color.Blue == 5 );

	assert( int Size.Large == 2 );

	assert( int Shape.Circle == 0 );
	assert( int Shape.Square == 3 );
}
