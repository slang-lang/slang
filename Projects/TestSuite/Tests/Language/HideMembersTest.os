#!/usr/bin/env slang

public object Text {
	public void Constructor( string value ) {
		mValue = value;
	}

	public string get() const {
		return mValue;
	}

	private string mValue;
}

public object Base {
	public int inherited = 1;
}

// locals and parameters hide members with the same name
public object Hider extends Base {
	public void Constructor( int costs ) {
		this.costs = costs;
		text = new Text( "member" );
	}

	public int getCosts() const {
		return costs;
	}

	public string error() const {
		return "method";
	}

	public int assign() modify {
		int costs = 2;
		costs = 3;

		return costs;
	}

	public int assignInConstMethod() const {
		int costs = 4;
		costs += 1;

		return costs;
	}

	public int block() const {
		if ( true ) {
			int costs = 6;
			assert( costs == 6 );
		}

		// the local is gone, so this is the member again
		return costs;
	}

	public int inheritedMember() const {
		int inherited = 7;

		return inherited;
	}

	public string localObject() const {
		Text text = new Text( "local" );

		return text.get();
	}

	public int loop() const {
		int sum;
		for ( int costs = 0; costs < 4; costs++ ) {
			sum += costs;
		}

		return sum;
	}

	public int method() const {
		int error = 8;
		if ( error ) {
			return error;
		}

		return 0;
	}

	public string methodCall() const {
		int error = 8;
		assert( error == 8 );

		return error();
	}

	public int parameter( int costs ) const {
		return costs + this.costs;
	}

	public int costs;
	public Text text;
}

private void check( bool condition, string name ) throws {
	if ( !condition ) {
		throw name + " failed!";
	}
}

public void Main( int argc = 0, string args = "" ) throws {
	var hider = new Hider( 1 );

	check( hider.getCosts() == 1, "Constructor" );
	check( hider.assign() == 3, "assign" );
	check( hider.getCosts() == 1, "member after assign" );
	check( hider.assignInConstMethod() == 5, "assignInConstMethod" );
	check( hider.block() == 1, "block" );
	check( hider.inheritedMember() == 7, "inheritedMember" );
	check( hider.localObject() == "local", "localObject" );
	check( hider.loop() == 6, "loop" );
	check( hider.method() == 8, "method" );
	check( hider.methodCall() == "method", "methodCall" );
	check( hider.parameter( 10 ) == 11, "parameter" );
	check( hider.getCosts() == 1, "member" );
}
