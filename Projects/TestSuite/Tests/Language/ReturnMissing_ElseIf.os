#!/usr/bin/env slang

private int Value(bool value) {
	if ( value ) {
		return 1;
	}
	else if ( !value ) {
		return 2;
	}
}

public void Main(int argc = 0, string args = "") {
	Value(false);
}
