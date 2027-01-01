#!/usr/bin/env slang

private int Value(bool value) {
	try {
		if ( !value ) {
			throw "failed";
		}

		return 1;
	}
	catch ( string e ) {
		print( e );
	}
}

public void Main(int argc = 0, string args = "") {
	Value(false);
}
