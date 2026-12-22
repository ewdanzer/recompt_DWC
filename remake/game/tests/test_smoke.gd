extends RefCounted
## The C++ extension loads and answers.


func test_version() -> bool:
	return RemakeInfo.new().version() == "0.1.0"
