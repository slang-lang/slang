#!/usr/bin/env slang

public object Box {
	public int Value = 42;
}

public void Main( int argc = 0, string args = "" ) {
	Box box = new Box();
	box.Value = 173;
	assert( ReadValue( box ) == 173 );

	Box created = CreateBox();
	assert( created.Value == 42 );
	assert( ReadValue( created ) == 42 );

	created.Value = 7;
	assert( ReadValue( created ) == 7 );
}
