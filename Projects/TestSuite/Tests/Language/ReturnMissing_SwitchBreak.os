#!/usr/bin/env slang

private int Value(bool value) {
	switch ( value ) {
		case true: { return 1; }
		default: { break; return 2; }
	}
}

public void Main(int argc = 0, string args = "") {
	Value(false);
}
