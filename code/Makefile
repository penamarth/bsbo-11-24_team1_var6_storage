CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic
SOURCES := $(wildcard *.cpp shared/*.cpp stock/*.cpp fulfillment/*.cpp transfers/*.cpp)
HEADERS := $(wildcard *.h shared/*.h stock/*.h fulfillment/*.h transfers/*.h)

warehouse_demo: $(SOURCES) $(HEADERS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -I. $(SOURCES) $(LDFLAGS) -o $@

.PHONY: test
test: warehouse_demo
	python3 tests/regression.py ./warehouse_demo
	python3 tests/scenarios.py ./warehouse_demo
	@tmp=$$(mktemp -d); trap 'rmdir "$$tmp"' EXIT; \
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -I. tests/contexts.cpp $(filter-out main.cpp,$(SOURCES)) $(LDFLAGS) -o "$$tmp/contexts" && \
	"$$tmp/contexts" > "$$tmp/output"; result=$$?; tail -n 1 "$$tmp/output"; \
	$(RM) "$$tmp/contexts" "$$tmp/output"; exit $$result
