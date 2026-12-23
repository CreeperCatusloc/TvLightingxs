/* Modulo NaCl: recibe ordenes de la pagina y le cuenta el estado de la luz. */
#include "luces.h"
#include <nacl_io/nacl_io.h>
#include <ppapi/cpp/core.h>
#include <ppapi/cpp/instance.h>
#include <ppapi/cpp/module.h>
#include <ppapi/cpp/var.h>
#include <ppapi/c/pp_errors.h>
#include <ppapi/utility/completion_callback_factory.h>
#include <string>

namespace {
class Luces : public pp::Instance {
 public:
  explicit Luces(PP_Instance i) : pp::Instance(i), avisos_(this) {}
  virtual ~Luces() { avisos_.CancelAll(); luces_orden("salir"); }
  virtual bool Init(uint32_t, const char *[], const char *[]) {
    if (nacl_io_init_ppapi(pp_instance(), pp::Module::Get()->get_browser_interface())) return false;
    Contar(PP_OK);
    return true;
  }
  virtual void HandleMessage(const pp::Var &m) { if (m.is_string()) luces_orden(m.AsString().c_str()); }
 private:
  void Contar(int32_t r) {
    char texto[400];
    if (r == PP_ERROR_ABORTED) return;
    luces_estado(texto, sizeof(texto));
    if (ultimo_ != texto) { ultimo_ = texto; PostMessage(pp::Var(ultimo_)); }
    pp::Module::Get()->core()->CallOnMainThread(100, avisos_.NewCallback(&Luces::Contar));
  }
  pp::CompletionCallbackFactory<Luces> avisos_;
  std::string ultimo_;
};
class Modulo : public pp::Module { public: virtual pp::Instance *CreateInstance(PP_Instance i) { return new Luces(i); } };
}
namespace pp { Module *CreateModule() { return new Modulo(); } }
