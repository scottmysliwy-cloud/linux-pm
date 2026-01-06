# Makefile for power management CLI

CC = gcc
CFLAGS = -Wall -Wextra -O2 -g

TARGET = power-mgmt
SRCDIR = src

SOURCES = $(SRCDIR)/main.c
OBJECTS = $(SOURCES:.c=.o)

PREFIX ?= /usr
BINDIR = $(PREFIX)/bin

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(TARGET) $(OBJECTS)

install: $(TARGET)
	install -D -m 755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

.PHONY: all clean install uninstall
