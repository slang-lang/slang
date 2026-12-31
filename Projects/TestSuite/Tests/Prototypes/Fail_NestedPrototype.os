#!/usr/bin/env slang

public object Box<T> {
	public T mValue;
}

public void Main(int argc = 0, string args = "") {
	// nested prototypes are not supported
	var box = new Box<Box<int> >();
}
