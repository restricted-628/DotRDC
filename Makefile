.DEFAULT_GOAL := all
CONFIG ?= Debug
.PHONY: all
all:
	@python3 -Bu xcast/build.py "$(CONFIG)"
