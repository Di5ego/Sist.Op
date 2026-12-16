#ifndef PROCESO_H
#define PROCESO_H
// PID del proceso actual (1.4: el buscador debe mostrar su PID).
#if defined(_WIN32)
  #include <process.h>
  inline long pidActual() { return static_cast<long>(_getpid()); }
#else
  #include <unistd.h>
  inline long pidActual() { return static_cast<long>(getpid()); }
#endif
#endif  // PROCESO_H
