import std;
import agentic_cmake.qt.core;
import agentic_cmake.model.project;
import agentic_cmake.gui.palette;
using namespace agentic_cmake;
using namespace agentic_cmake::gui;
std::string h(Color c){return std::format("#{:02x}{:02x}{:02x}",c.red,c.green,c.blue);}
int main(int argc,char**argv){
  QCoreApplication app(argc,argv);
  std::ofstream svg("swatches.svg");
  svg<<"<svg xmlns='http://www.w3.org/2000/svg' width='760' height='330' font-family='sans-serif'>";
  int row=0;
  for(const auto& p: built_in_palettes()){
    std::println("id={} name={}", p.id, display_name(p).toStdString());
    auto q=palette_by_id(p.id);
    std::println("  by_id same: {}", q.id==p.id);
    std::println("  window {} base {} text {} muted {} border {} accent {} selection {}",h(p.window),h(p.base),h(p.text),h(p.muted),h(p.border),h(p.accent),h(p.selection));
    std::println("  text/window contrast {:.2f}", contrast_ratio(p.text,p.window));
    using enum model::TargetType;
    std::array types{Executable,StaticLibrary,SharedLibrary,InterfaceLibrary,ModuleLibrary,Utility};
    std::array<const char*,6> nm{"exe","static","shared","iface","module","unknown"};
    std::set<Color> s; int y=row*110;
    svg<<std::format("<rect x='0' y='{}' width='760' height='110' fill='{}'/><text x='10' y='{}' fill='{}'>{} (text on window, muted <tspan fill='{}'>muted</tspan>, <tspan fill='{}'>accent</tspan>)</text>",y,h(p.window),y+20,h(p.text),display_name(p).toStdString(),h(p.muted),h(p.accent));
    for(int i=0;i<6;++i){auto c=type_color(p,types[i]); s.insert(c);
      std::println("  {} {} contrast {:.2f}",nm[i],h(c),contrast_ratio(c,p.window));
      svg<<std::format("<rect x='{}' y='{}' width='110' height='50' rx='6' fill='{}' stroke='{}'/><text x='{}' y='{}' fill='{}' font-size='12'>{}</text>",10+i*122,y+35,h(p.base),h(c),18+i*122,y+65,h(c),nm[i]);}
    std::println("  distinct type colors: {}", s.size());
    ++row;
  }
  svg<<"</svg>";
  for(auto id: {"nope","","LIGHT"}) std::println("by_id('{}') -> {}", id, palette_by_id(id).id);
}
