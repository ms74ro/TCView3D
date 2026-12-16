// Generates test STEP files with OpenCascade: a filleted block with a hole + a sphere/cone assembly
#include <STEPControl_Writer.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepFilletAPI_MakeFillet.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <BRep_Builder.hxx>
#include <gp_Trsf.hxx>
int main(int, char** argv) {
    TopoDS_Shape box = BRepPrimAPI_MakeBox(60, 40, 20).Shape();
    BRepFilletAPI_MakeFillet fil(box);
    for (TopExp_Explorer e(box, TopAbs_EDGE); e.More(); e.Next()) fil.Add(4.0, TopoDS::Edge(e.Current()));
    TopoDS_Shape part = fil.Shape();
    TopoDS_Shape hole = BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(30, 20, -1), gp_Dir(0, 0, 1)), 9, 30).Shape();
    part = BRepAlgoAPI_Cut(part, hole).Shape();
    STEPControl_Writer w; w.Transfer(part, STEPControl_AsIs); w.Write((std::string(argv[1]) + "/block_hole.step").c_str());
    TopoDS_Compound c; BRep_Builder b; b.MakeCompound(c);
    b.Add(c, part);
    gp_Trsf t; t.SetTranslation(gp_Vec(80, 0, 0)); b.Add(c, BRepBuilderAPI_Transform(BRepPrimAPI_MakeSphere(18).Shape(), t).Shape());
    STEPControl_Writer w2; w2.Transfer(c, STEPControl_AsIs); w2.Write((std::string(argv[1]) + "/assembly.stp").c_str());
    return 0;
}
