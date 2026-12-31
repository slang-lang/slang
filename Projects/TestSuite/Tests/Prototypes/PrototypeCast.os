#!/usr/bin/env slang

import System.Collections.List;
import System.Collections.Pair;

public void Main(int argc = 0, string args = "") {
	assert( TestCase1() );
	assert( TestCase2() );
	assert( TestCase3() );
	assert( TestCase4() );
}

private bool TestCase1() {
	print("TestCase 1: '>>' closes both the prototype and the cast");

	var l = new List<string>();
	l.push_back("a");
	l.push_back("b");

	return cast<List<string>>( l ).size() == 2;
}

private bool TestCase2() {
	print("TestCase 2: more than one prototype type");

	var p = new Pair<string, int>("key", 173);

	return cast<Pair<string, int>>( p ).first == "key";
}

private bool TestCase3() {
	print("TestCase 3: whitespace between the closing tokens");

	var l = new List<string>();
	l.push_back("a");

	return cast<List<string> >( l ).size() == 1;
}

private bool TestCase4() {
	print("TestCase 4: the cast's result has the complete prototype type");

	var p = new Pair<string, int>("key", 173);

	Pair<string, int> typed = cast<Pair<string, int>>( p );
	var inferred = cast<Pair<string, int>>( p );

	return typed.first == "key" && inferred.second == 173;
}
