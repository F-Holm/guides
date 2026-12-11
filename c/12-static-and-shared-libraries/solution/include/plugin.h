#ifndef TEXTKIT_PLUGIN_H
#define TEXTKIT_PLUGIN_H

#define TEXTKIT_PLUGIN_API 1

/* Every plugin exports one object of this type named `textkit_plugin`.
 * Exporting data (not functions) lets the host check api_version first, and
 * avoids converting dlsym's void * into a function pointer. */
struct textkit_plugin {
    int api_version;
    const char *name;
    void (*transform)(char *text); /* modifies text in place */
};

#if defined(__GNUC__)
#define TEXTKIT_PLUGIN_EXPORT __attribute__((visibility("default")))
#else
#define TEXTKIT_PLUGIN_EXPORT
#endif

#endif /* TEXTKIT_PLUGIN_H */
