# Use with make -f Makefile -f tools/walkthrough/tour.mk ...
FILM = tools/walkthrough
STUDIO ?= build/walkthrough
$(STUDIO)/capture: $(FILM)/capture.c $(FILM)/shots.h $(FILM)/strip.h src/diagnostics.c $(filter-out $(OUT)/main.o $(OUT)/diagnostics.o,$(OBJS))
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LINKFLAGS) $< $(filter %.o,$^) $(LDLIBS) -o $@

$(STUDIO)/score: $(FILM)/score.c src/sound.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LINKFLAGS) $< $(LDLIBS) -o $@

-include $(STUDIO)/capture.d $(STUDIO)/score.d

$(STUDIO)/five: $(FILM)/five.c $(FILM)/five-shots.h src/diagnostics.c $(filter-out $(OUT)/main.o $(OUT)/diagnostics.o,$(OBJS))
	@mkdir -p $(STUDIO)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LINKFLAGS) $< $(filter %.o,$^) $(LDLIBS) -o $@

-include $(STUDIO)/five.d
