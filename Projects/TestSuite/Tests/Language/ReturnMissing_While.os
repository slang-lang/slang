#!/usr/bin/env slang

private int Value(bool value) {
	while ( value ) {
		return 1;
	}
}

public void Main(int argc = 0, string args = "") {
	Value(false);
}
