#!/usr/bin/env slang

public enum Color {
	Red,
	Green,
	Blue
	;
}

private int Value(bool value) {
	Color color = Color.Blue;

	// the duplicate case must not hide the missing one
	switch ( color ) {
		case Color.Red: { return 1; }
		case Color.Green: { return 2; }
		case Color.Green: { return 3; }
	}
}

public void Main(int argc = 0, string args = "") {
	Value(false);
}
