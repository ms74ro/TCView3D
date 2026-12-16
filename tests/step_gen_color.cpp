// Colored STEP test files via XCAF: red block with a green face + blue sphere, and a placed assembly instance
#include <STEPCAFControl_Writer.hxx>
#include <TDocStd_Application.hxx>
#include <TDocStd_Document.hxx>
#include <BinXCAFDrivers.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <XCAFDoc_ColorTool.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Trsf.hxx>
#include <TopLoc_Location.hxx>
#include <Quantity_Color.hxx>
int main(int, char** argv) {
    occ::handle<TDocStd_Application> app = new TDocStd_Application();
    BinXCAFDrivers::DefineFormat(app);
    occ::handle<TDocStd_Document> doc; app->NewDocument("BinXCAF", doc);
    auto st = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
    auto ct = XCAFDoc_DocumentTool::ColorTool(doc->Main());
    TopoDS_Shape box = BRepPrimAPI_MakeBox(40, 30, 20).Shape();
    TopoDS_Shape sph = BRepPrimAPI_MakeSphere(14).Shape();
    TDF_Label lb = st->AddShape(box, false), ls = st->AddShape(sph, false);
    ct->SetColor(lb, Quantity_Color(0.85, 0.15, 0.1, Quantity_TOC_sRGB), XCAFDoc_ColorSurf);
    ct->SetColor(ls, Quantity_Color(0.1, 0.3, 0.9, Quantity_TOC_sRGB), XCAFDoc_ColorSurf);
    TopExp_Explorer fx(box, TopAbs_FACE);
    TDF_Label lf = st->AddSubShape(lb, fx.Current());
    if (!lf.IsNull()) ct->SetColor(lf, Quantity_Color(0.1, 0.7, 0.2, Quantity_TOC_sRGB), XCAFDoc_ColorSurf);
    TDF_Label asmb = st->NewShape();
    gp_Trsf t1; t1.SetTranslation(gp_Vec(0, 0, 0)); gp_Trsf t2; t2.SetTranslation(gp_Vec(55, 10, 0));
    st->AddComponent(asmb, lb, TopLoc_Location(t1));
    st->AddComponent(asmb, ls, TopLoc_Location(t2));
    gp_Trsf t3; t3.SetTranslation(gp_Vec(0, 50, 0));
    st->AddComponent(asmb, lb, TopLoc_Location(t3));      // second instance of the block
    st->UpdateAssemblies();
    STEPCAFControl_Writer w; w.SetColorMode(true);
    w.Transfer(doc);
    w.Write((std::string(argv[1]) + "/colored_assembly.step").c_str());
    return 0;
}
