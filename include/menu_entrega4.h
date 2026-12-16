#ifndef MENU_ENTREGA4_H
#define MENU_ENTREGA4_H
// ============================================================================
// ENTREGA 4 - Opciones nuevas del MENU PRINCIPAL (sistope.exe)
// Cada opcion valida lo necesario y ejecuta un programa externo (llamada a sistema).
// ============================================================================
#include <string>

void menuBuscadorSistOpe(const std::string& usuario, const std::string& perfil);      // 1.1 / 1.2
void menuRendimientoIndice(const std::string& usuario, const std::string& perfil);    // 2.A.1
void menuEstadisticasJuego();                                                         // 2.B.1
void menuAnalisisBuscador();                                                          // 1.17

#endif  // MENU_ENTREGA4_H
