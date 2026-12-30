
#ifndef Slang_Core_Core_Runtime_ExceptionData_h
#define Slang_Core_Core_Runtime_ExceptionData_h


// Library includes
#include <memory>
#include <string>

// Project includes
#include <Core/Common/Position.h>

// Forward declarations

// Namespace declarations


namespace Slang {
namespace Runtime {

// Forward declarations
class Object;

class ExceptionData
{
public:
	ExceptionData();
	// takes ownership of the given data object
	explicit ExceptionData(Object* data, Common::Position position = Common::Position(), std::string stackTrace = "");

public:
	Object* getData() const;
	const Common::Position& getPosition() const;
	const std::string& getStackTrace() const;

private:
	// shared by all copies, deleted together with the last one
	std::shared_ptr<Object> mData;
	Common::Position mPosition;
	std::string mStackTrace;
};


}
}


#endif
