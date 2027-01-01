#!/usr/bin/env slang

// every method in here returns a value on all of its paths

public enum Color {
	Red,
	Green,
	Blue
	;
}

public void Main(int argc = 0, string args = "") {
	assert( IfElse(true) == 1 );
	assert( IfElse(false) == 3 );
	assert( EndlessWhile() == 3 );
	assert( EndlessFor() == 2 );
	assert( AfterBreak() == 5 );
	assert( SwitchDefault(1) == 1 );
	assert( SwitchDefault(7) == 2 );
	assert( SwitchEnum(Color.Red) == 1 );
	assert( SwitchEnum(Color.Blue) == 3 );
	assert( TryCatch(false) == 1 );
	assert( TryCatch(true) == 2 );
	assert( Finally() == 4 );
	assert( NestedBlock() == 6 );
}

private int IfElse(bool value) {
	if ( value ) {
		return 1;
	}
	else if ( argumentIsSet(value) ) {
		return 2;
	}
	else {
		return 3;
	}
}

private bool argumentIsSet(bool value) {
	return value;
}

private int EndlessWhile() {
	int count = 0;

	while ( true ) {
		count++;

		if ( count == 3 ) {
			return count;
		}
	}
}

private int EndlessFor() {
	for ( int i = 0; ; i++ ) {
		if ( i == 2 ) {
			return i;
		}
	}
}

private int AfterBreak() {
	while ( true ) {
		break;
	}

	return 5;
}

private int SwitchDefault(int value) {
	switch ( value ) {
		case 1: { return 1; }
		default: { return 2; }
	}
}

private int SwitchEnum(Color color) {
	switch ( color ) {
		case Color.Red: { return 1; }
		case Color.Green: { return 2; }
		case Color.Blue: { return 3; }
	}
}

private int TryCatch(bool fail) {
	try {
		if ( fail ) {
			throw "failed";
		}

		return 1;
	}
	catch ( string e ) {
		return 2;
	}
}

private int Finally() {
	try {
		print("try");
	}
	finally {
		return 4;
	}
}

private int NestedBlock() {
	{
		return 6;
	}
}

private int ExitOnly() {
	exit( 1 );
}

private int ThrowOnly() throws {
	throw "always";
}
