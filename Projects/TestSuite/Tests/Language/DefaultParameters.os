#!/usr/bin/env slang

public object Box {
	public void Constructor() { }
}

private int number( Box box, int value = 5 ) {
	return value;
}

private string text( Box box, string value = "default" ) {
	return value;
}

public void Main( int argc = 0, string args = "" ) {
	var box = new Box();

	// a default value must not get affected by the preceding argument
	assert( number( box ) == 5 );
	assert( number( box, 7 ) == 7 );
	assert( text( box ) == "default" );
	assert( text( box, "set" ) == "set" );
}
