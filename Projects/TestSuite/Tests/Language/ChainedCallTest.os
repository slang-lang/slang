#!/usr/bin/env slang

public object Text {
	public void Constructor( string value = "" ) {
		mValue = value;
	}

	public Text append( string value ) modify {
		mValue += value;

		return this;
	}

	public string echo( string value ) const {
		return value;
	}

	public string get() const {
		return mValue;
	}

	private string mValue;
}

public object Caller {
	public void Constructor() {
		mMember = "member of caller";
	}

	public string passMember() const {
		return new Text().echo( mMember );
	}

	public string passMethodResult() const {
		return new Text().echo( provide() );
	}

	private string provide() const {
		return "method of caller";
	}

	private string mMember;
}

public void Main( int argc = 0, string args = "" ) {
	assert( TestCase1( "parameter" ) );
	assert( TestCase2() );
	assert( TestCase3() );
	assert( TestCase4() );
	assert( TestCase5() );
}

private bool TestCase1( string param ) {
	print( "TestCase 1: pass local variables and parameters" );

	string local = "local";

	assert( new Text().echo( local ) == "local" );
	assert( new Text().echo( param ) == "parameter" );
	assert( new Text().echo( local + param ) == "localparameter" );

	return true;
}

private bool TestCase2() {
	print( "TestCase 2: pass variables of nested scopes" );

	string result;
	for ( int i = 0; i < 3; i++ ) {
		string inner = "i" + i;

		result += new Text().echo( inner );
	}

	return result == "i0i1i2";
}

private bool TestCase3() {
	print( "TestCase 3: local variable is named like a member of the called object" );

	string mValue = "local";

	return new Text( "member" ).echo( mValue ) == "local";
}

private bool TestCase4() {
	print( "TestCase 4: multiple and nested chained calls" );

	string a = "a";
	string b = "b";

	assert( new Text().append( a ).append( b ).get() == "ab" );
	assert( new Text().echo( new Text( a ).append( b ).get() ) == "ab" );

	return true;
}

private bool TestCase5() {
	print( "TestCase 5: pass members and method results of the calling object" );

	var caller = new Caller();

	assert( caller.passMember() == "member of caller" );
	assert( caller.passMethodResult() == "method of caller" );

	return true;
}

