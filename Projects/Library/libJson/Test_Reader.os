#!/usr/bin/env slang

// Library imports

// Project imports
import Reader;


public void Main(int argc, string args) {
	assert( TestCase1() );
	assert( TestCase2() );
	assert( TestCase3() );
	assert( TestCase4() );
	assert( TestCase5() );
	assert( TestCase6() );
	assert( TestCase7() );
	assert( TestCase8() );
}

private bool TestCase1() {
    try {
        //var str = "{ \"key1\": \"value\" }";
        //var str = "{ \"key1\": \"value\", \"key2\": \"value\", \"key3\": \"value\" }";
        //var str = "[]";
        //var str = "{ \"key1\": [1, 2] }";
        var str = "{ \"key1\": [ { \"key2\": \"value\" }, 2] }";

        print( str );               // input string

        var reader = new JsonReader();
        var value = reader.parse( str );
        assert( value );

        print( value.toString() );  // output string

        return true;
   }
   catch ( string e ) {
	   print( "Exception: " + e );
   }
   catch ( IException e ) {
	   print( "Exception: " + e.what() );
   }

   return false;
}

private bool TestCase2() {
	print( "Read negative number" );

	try {
		var str = "{ \"key\": -1 }";
		print( str );

		var reader = new JsonReader();
		var value = reader.parse( str );
		assert( value );

		print( value.toString() );

		return true;
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
	}

	return false;
}

private bool TestCase3() {
	print( "Read exponential number" );

	try {
		var str = "{ \"key\": 7e-5 }";
		print( str );

		var reader = new JsonReader();
		var value = reader.parse( str );
		assert( value );

		print( value.toString() );

		return true;
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
	}

	return false;
}

private bool TestCase4() {
	print( "TestCase 4: escape sequences" );

	try {
		var str = "{ \"key\": \"string \\\"escape\\\" string\" }";
		print( str );

		var reader = new JsonReader();
		var value = reader.parse( str );
		assert( value );

		print( value.toString() );

		return true;
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
	}

	return false;
}

private bool TestCase5() {
	print( "TestCase 5: null values" );

	try {
		var str = "{ \"key\": null }";
		print( str );

		var reader = new JsonReader();
		var value = reader.parse( str );
		assert( value );

		print( value.toString() );

		return true;
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
	}

	return false;
}

private bool TestCase6() {
	print( "TestCase 6: boolean values" );

	try {
		var str = "{ \"key\": true, \"key2\": false }";
		print( str );

		var reader = new JsonReader();
		var value = reader.parse( str );
		assert( value );

		print( value.toString() );

		return true;
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
	}

	return false;
}

private bool TestCase7() {
	print( "TestCase 7: access parsed objects and arrays" );

	try {
		JsonValue value = new JsonReader().parse( "{ \"object\": { \"key\": \"value\" }, \"array\": [ \"one\", \"two\" ] }" );
		assert( value.asBool() );
		assert( value.asString() == value.toString() );

		JsonObject obj = value.asObject();
		assert( obj.size() == 2 );
		assert( obj[ "object" ].asObject().size() == 1 );
		assert( obj[ "object" ].asObject().toString() == "{ \"key\": \"value\" }" );
		assert( obj[ "array" ].asBool() );
		assert( obj[ "array" ].asArray().size() == 2 );
		assert( obj[ "array" ].asString() == "[ \"one\", \"two\" ]" );

		// changes are visible in the parsed value
		obj.addMember( "new", "member" );
		assert( value.asObject().size() == 3 );

		// values which wrap an object
		var wrapped = new JsonValue( obj );
		assert( wrapped.asObject().size() == 3 );
		assert( wrapped.asString() == obj.toString() );

		return true;
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
	}

	return false;
}

private bool TestCase8() {
	print( "TestCase 8: access with wrong type" );

	int count;

	try {
		var value = new JsonReader().parse( "[ 1 ]" );
		value.asObject();
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
		count++;
	}

	try {
		var value = new JsonReader().parse( "{ \"key\": 1 }" );
		value.asArray();
	}
	catch ( IException e ) {
		print( "Exception: " + e.what() );
		count++;
	}

	return count == 2;
}

