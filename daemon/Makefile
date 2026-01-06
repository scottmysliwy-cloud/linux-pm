# Makefile for power management daemon

CC = gcc
CFLAGS = -Wall -Wextra -O2 -g
LDFLAGS = -lconfig

TARGET = power-mgmt-daemon
SRCDIR = src
OBJDIR = obj

SOURCES = $(wildcard $(SRCDIR)/*.c)
OBJECTS = $(SOURCES:$(SRCDIR)/%.c=$(OBJDIR)/%.o)

PREFIX ?= /usr
SBINDIR = $(PREFIX)/sbin

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR):
	mkdir -p $(OBJDIR)

clean:
	rm -rf $(OBJDIR) $(TARGET)

install: $(TARGET)
	install -D -m 755 $(TARGET) $(DESTDIR)$(SBINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(SBINDIR)/$(TARGET)

.PHONY: all clean install uninstall
