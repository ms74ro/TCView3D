// STEP (ISO 10303-21) import through OpenCascade: reads the file (with colors, assemblies), tessellates every face,
// returns a triangle soup in mm. pos: 9 floats per triangle, col: rgb per vertex (same size as pos).
#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <algorithm>

#include <STEPControl_Reader.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepBndLib.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <Poly_Triangulation.hxx>
#include <gp_Trsf.hxx>
#include <gp_Pnt.hxx>
#include <Message.hxx>
#include <Message_Printer.hxx>
#include <TDocStd_Application.hxx>
#include <TDocStd_Document.hxx>
#include <BinXCAFDrivers.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <XCAFPrs_DocumentExplorer.hxx>
#include <XCAFPrs_DocumentNode.hxx>
#include <XCAFPrs_Style.hxx>
#include <RWMesh_FaceIterator.hxx>
#include <Quantity_Color.hxx>
#include <Quantity_ColorRGBA.hxx>
#include <TDF_LabelSequence.hxx>

static const float kDefR = 0.62f, kDefG = 0.73f, kDefB = 0.88f;

static void PushVertex(std::vector<float>& pos, std::vector<float>& col, const gp_Pnt& p, const float* rgb) {
    pos.push_back((float)p.X()); pos.push_back((float)p.Y()); pos.push_back((float)p.Z());
    col.push_back(rgb[0]); col.push_back(rgb[1]); col.push_back(rgb[2]);
}

static double Deflection(const TopoDS_Shape& shape) {
    Bnd_Box box;
    BRepBndLib::Add(shape, box);
    if (box.IsVoid()) return 0;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    double diag = std::sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0) + (z1 - z0) * (z1 - z0));
    return diag > 0 ? diag * 0.0004 : 1e-3;
}

// colors + assemblies
static bool LoadCaf(const std::string& text, std::vector<float>& pos, std::vector<float>& col, bool& anyColor) {
    occ::handle<TDocStd_Application> app = new TDocStd_Application();
    BinXCAFDrivers::DefineFormat(app);
    occ::handle<TDocStd_Document> doc;
    app->NewDocument("BinXCAF", doc);
    if (doc.IsNull()) return false;

    std::istringstream in(text);
    STEPCAFControl_Reader reader;
    reader.SetColorMode(true);
    reader.SetNameMode(false);
    reader.SetLayerMode(false);
    if (reader.ReadStream("model.step", in) != IFSelect_RetDone) return false;
    if (!reader.Transfer(doc)) return false;

    occ::handle<XCAFDoc_ShapeTool> shapeTool = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
    TDF_LabelSequence roots;
    shapeTool->GetFreeShapes(roots);
    if (roots.Length() == 0) return false;

    // tessellate all roots once (triangulation is stored on the shared TShapes)
    for (int i = 1; i <= roots.Length(); i++) {
        TopoDS_Shape s = XCAFDoc_ShapeTool::GetShape(roots.Value(i));
        if (s.IsNull()) continue;
        double d = Deflection(s);
        if (d > 0) BRepMesh_IncrementalMesh mesher(s, d, false, 0.2, true);
    }

    for (XCAFPrs_DocumentExplorer ex(doc, XCAFPrs_DocumentExplorerFlags_None); ex.More(); ex.Next()) {
        const XCAFPrs_DocumentNode& node = ex.Current();
        if (node.IsAssembly) continue;
        for (RWMesh_FaceIterator fi(node.RefLabel, node.Location, true, node.Style); fi.More(); fi.Next()) {
            if (fi.IsEmptyMesh()) continue;
            float rgb[3] = {kDefR, kDefG, kDefB};
            if (fi.HasFaceColor()) {
                double r, g, b;
                fi.FaceColor().GetRGB().Values(r, g, b, Quantity_TOC_sRGB);
                rgb[0] = (float)r; rgb[1] = (float)g; rgb[2] = (float)b;
                anyColor = true;
            }
            for (int t = fi.ElemLower(); t <= fi.ElemUpper(); t++) {
                Poly_Triangle tri = fi.TriangleOriented(t);
                for (int k = 1; k <= 3; k++) PushVertex(pos, col, fi.NodeTransformed(tri.Value(k)), rgb);
            }
        }
    }
    return !pos.empty();
}

// geometry only (fallback)
static bool LoadPlain(const std::string& text, std::vector<float>& pos, std::vector<float>& col) {
    std::istringstream in(text);
    STEPControl_Reader reader;
    if (reader.ReadStream("model.step", in) != IFSelect_RetDone) return false;
    if (reader.TransferRoots() <= 0) return false;
    TopoDS_Shape shape = reader.OneShape();
    if (shape.IsNull()) return false;
    double d = Deflection(shape);
    if (d <= 0) return false;
    BRepMesh_IncrementalMesh mesher(shape, d, false, 0.2, true);
    const float rgb[3] = {kDefR, kDefG, kDefB};
    for (TopExp_Explorer ex(shape, TopAbs_FACE); ex.More(); ex.Next()) {
        const TopoDS_Face& face = TopoDS::Face(ex.Current());
        TopLoc_Location loc;
        occ::handle<Poly_Triangulation> tri = BRep_Tool::Triangulation(face, loc);
        if (tri.IsNull()) continue;
        gp_Trsf tr = loc.Transformation();
        bool rev = face.Orientation() == TopAbs_REVERSED;
        for (int i = 1; i <= tri->NbTriangles(); i++) {
            int a, b, c;
            tri->Triangle(i).Get(a, b, c);
            if (rev) std::swap(b, c);
            int idx[3] = {a, b, c};
            for (int k = 0; k < 3; k++) PushVertex(pos, col, tri->Node(idx[k]).Transformed(tr), rgb);
        }
    }
    return !pos.empty();
}

bool LoadStepTriangles(const char* data, size_t size, std::vector<float>& pos, std::vector<float>& col, bool& anyColor) {
    anyColor = false;
    try {
        Message::DefaultMessenger()->RemovePrinters(STANDARD_TYPE(Message_Printer));   // silence OCCT console output
        std::string text(data, size);
        try {
            pos.clear(); col.clear();
            if (LoadCaf(text, pos, col, anyColor)) return true;
        } catch (...) {}
        pos.clear(); col.clear(); anyColor = false;
        return LoadPlain(text, pos, col);
    } catch (...) {
        return false;
    }
}
