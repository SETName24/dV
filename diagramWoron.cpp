#include "stdafx.h"
#include "diagramWoron.h"
#include "WoronowDlg.h"
#include <qt/qtwinmigrate/qwinwidget.h>

#define BOOST_NO_CXX11_CHAR16_T
#define BOOST_NO_CXX11_CHAR32_T
#define BOOST_NO_CXX11_HDR_TYPEINDEX
#define BOOST_NO_STD_WSTRING

//#include <boost/geometry.hpp>
//#include <boost/geometry/geometries/point_xy.hpp>
#include <boost/geometry/geometries/segment.hpp>
//#include <boost/geometry/index/rtree.hpp>
#include <boost/polygon/voronoi.hpp>
#include <random>
using namespace boost::polygon;
typedef point_data<double> boost_point;
//
//#include "hostUI.h"
//#include "hostQt.h"
diagramWoron::diagramWoron()
{
}

void getIntersections(
    const AcGeLineSeg2d& seg,
    const AcDbPolyline* pPoly,
    std::vector<AcGePoint2d>& outPts
) {
    int n = pPoly->numVerts();
    for (int i = 0; i < n; ++i)
    {
        AcGePoint2d a, b;
        pPoly->getPointAt(i, a);
        pPoly->getPointAt((i + 1) % n, b);

        AcGeLineSeg2d edge(a, b);

        AcGePoint2d ip1;
       NRX::Boolean res=  seg.intersectWith(edge, ip1);

       if (res)
       {
           outPts.push_back(ip1);
       }
            

    }
}

bool isPointInsidePolyline(const AcDbPolyline* pPoly, const AcGePoint2d& pt)
{
    if (!pPoly)
        return false;

    int numVerts = pPoly->numVerts();
    int intersections = 0;

    for (int i = 0; i < numVerts; ++i) {
        AcGePoint2d v1, v2;
        pPoly->getPointAt(i, v1);
        pPoly->getPointAt((i + 1) % numVerts, v2); // Замкнуть полилинию

        // Проверка пересечения горизонтального луча с отрезком
        if ((v1.y > pt.y) != (v2.y > pt.y)) {
            double xIntersect = v1.x + (pt.y - v1.y) * (v2.x - v1.x) / (v2.y - v1.y);
            if (pt.x < xIntersect)
                intersections++;
        }
    }

    return (intersections % 2) == 1; // Нечётное = внутри
}

void clipEdgesInsidePolyline(
     std::vector<AcGeLineSeg2d>& edges,
    const AcDbPolyline* pPoly
) {
    std::vector<AcGeLineSeg2d> result;

    for (const auto& seg : edges)
    {
        // --- 1) Находим точки пересечения ---
        std::vector<AcGePoint2d> pts;
        getIntersections(seg, pPoly, pts);

        // --- 2) Добавляем концы сегмента ---
        pts.push_back(seg.startPoint());
        pts.push_back(seg.endPoint());

        // --- 3) Сортируем точки вдоль сегмента ---
        AcGeVector2d dir = seg.endPoint() - seg.startPoint();

        std::sort(pts.begin(), pts.end(),
            [&](auto& A, auto& B)
            {
                return (A - seg.startPoint()).dotProduct(dir) <
                    (B - seg.startPoint()).dotProduct(dir);
            }
        );

        // --- 4) Формируем пары (A,B) соседних точек ---
        for (size_t i = 0; i + 1 < pts.size(); i++)
        {
            AcGePoint2d A = pts[i];
            AcGePoint2d B = pts[i + 1];

            if (A.isEqualTo(B))
                continue;

            // midpoint
            AcGePoint2d mid = A + (B - A) * 0.5;

            // --- 5) Проверяем midpoint твоей функцией ---
            if (isPointInsidePolyline(pPoly, mid))
            {
                result.emplace_back(A, B);
            }
        }
    }

    edges=std::move( result);
}



void addPolyToDatabase(const std::vector<AcDbPolyline*>& polArr)
{
    AcDbBlockTable* pBT;
    acdbHostApplicationServices()->workingDatabase()->getBlockTable(pBT, AcDb::kForRead);

    AcDbBlockTableRecord* pBTR;
    pBT->getAt(ACDB_MODEL_SPACE, pBTR, AcDb::kForWrite);

    // Добавляем каждую полилинию из массива
    for (auto& poly : polArr) {
        AcDbObjectId id;
        pBTR->appendAcDbEntity(id, poly);
        poly->close();
    }

    // Закрываем объекты
    pBTR->close();
    pBT->close();
}

AcGePoint2d getPolylineCentroid(AcDbPolyline* pPoly)
{
    if (!pPoly || pPoly->numVerts() == 0)
        return AcGePoint2d(0, 0);

    AcGePoint2d sum(0, 0);
    int numVerts = pPoly->numVerts();

    for (int i = 0; i < numVerts; ++i) {
        AcGePoint2d pt;
        pPoly->getPointAt(i, pt);
        sum += pt.asVector();  // складываем все вершины
    }

    return AcGePoint2d(sum.x / numVerts, sum.y / numVerts); // делим на количество вершин
}

AcDbObjectId selectPoly()
{
	ads_name name;
	ads_point pt;
	AcDbObjectId id = NULL;
	while (true)
	{
		try
		{
			int res = acedEntSel(L"Укажите полилинию: ", name, pt);
			if (res != RTNORM)
			{
				if (res == RTCAN)
				{
					acutPrintf(_T("\nОперация отменена пользователем."));
					return NULL;
				}
				continue;
			}

			if (acdbGetObjectId(id, name) == Acad::eOk)
			{
				AcDbObjectPointer<AcDbPolyline> pPoly(id, AcDb::kForRead);
				if (pPoly.openStatus() == Nano::eOk)
				{
                    if (pPoly->isClosed()) {
                        break;
                    }
				}
				else
				{
					acutPrintf(_T("\nВыбранный объект не является полилинией"));
				}
			}
		}
		catch (...)
		{
			continue;
		}

	}
	return id;
}

std::vector<AcGePoint2d> buildClosedPolygon(const std::vector<AcGePoint2d>& segPts)
{
    std::vector<AcGePoint2d> ordered;

    if (segPts.empty()) return ordered;

    ordered.push_back(segPts[0]);
    AcGePoint2d curr = segPts[1];

    ordered.push_back(curr);

    while (true) {
        bool found = false;
        for (size_t i = 0; i < segPts.size(); i += 2) {
            if (segPts[i] == curr) {
                curr = segPts[i + 1];
                found = true;
                break;
            }
            else if (segPts[i + 1] == curr) {
                curr = segPts[i];
                found = true;
                break;
            }
        }
        if (!found) break;
        if (curr.isEqualTo(ordered.front())) break;
        ordered.push_back(curr);
    }

    return ordered;
}

double isLeft(const AcGePoint2d& A, const AcGePoint2d& B, const AcGePoint2d& P)
{
    return (B.x - A.x) * (P.y - A.y) - (B.y - A.y) * (P.x - A.x);

}

AcGePoint2d intersect(
    const AcGePoint2d& A, const AcGePoint2d& B,
    const AcGePoint2d& P, const AcGePoint2d& Q)
{

    double a1 = B.x - A.x;
    double b1 = B.y - A.y;

    double a2 = Q.x - P.x;
    double b2 = Q.y - P.y;

    double denom = a1 * b2 - b1 * a2;


    if (fabs(denom) < 1e-12)
        return P;

  

    double dx = P.x - A.x;
    double dy = P.y - A.y;

    double t = (dx * b2 - dy * a2) / denom;

    return AcGePoint2d(
        A.x + t * a1,
        A.y + t * b1
    );
}
const double EPS = 1e-10;
std::vector<AcGePoint2d> clipPolygon(
    const std::vector<AcGePoint2d>& subject,
    const std::vector<AcGePoint2d>& clip)
{
    std::vector<AcGePoint2d> output = subject;

    for (size_t i = 0; i < clip.size(); ++i) {
        AcGePoint2d A = clip[i];
        AcGePoint2d B = clip[(i + 1) % clip.size()];
        std::vector<AcGePoint2d> input = output;
        output.clear();

        if (input.empty()) break;

        for (size_t j = 0; j < input.size(); ++j) {
            AcGePoint2d P = input[j];
            AcGePoint2d Q = input[(j + 1) % input.size()];

            bool P_inside = isLeft(A, B, P) >= -EPS;
            bool Q_inside = isLeft(A, B, Q) >= -EPS;

            if (P_inside && Q_inside)
                output.push_back(Q);
            else if (P_inside && !Q_inside)
                output.push_back(intersect(A, B, P, Q));
            else if (!P_inside && Q_inside) {
                output.push_back(intersect(A, B, P, Q));
                output.push_back(Q);
            }
            // если обе точки снаружи — ничего не добавляем
        }
    }

  //  removeDuplicateVertices(output);
    return output;
}

void buildVoronoi(std::vector<AcGePoint2d>& points,AcDbPolyline* pPoly,std::vector<AcDbPolyline*>& polArr)
{

    if (points.size() < 2)
        return;

    //// Конвертируем точки в Boost
    std::vector<boost_point> boostPoints;
    boostPoints.reserve(points.size());
    for (const auto& p : points) {
        boostPoints.emplace_back(p.x, p.y);
    }

    //// Строим диаграмму Вороного
    voronoi_diagram<double> vd;
    construct_voronoi(boostPoints.begin(), boostPoints.end(), &vd);

    vd.cells();

    std::vector<std::vector<AcGePoint2d>> cellPolygons;
    for (const auto& cell : vd.cells())
    {
        if (cell.is_degenerate()) continue;

        const auto* edge = cell.incident_edge();
        const auto* e = edge;
        std::vector<AcGePoint2d> pts;

        do {
            if (e->is_primary() && !e->is_infinite()) {
                auto p0 = e->vertex0();
                auto p1 = e->vertex1();
                if (p0 && p1) {
                    pts.emplace_back(p0->x(), p0->y());
                    pts.emplace_back(p1->x(), p1->y());
                }
            }
            e = e->next();
        } while (e != edge);

        // возможно будут повторяющиеся точки → потом уберём
        cellPolygons.push_back(pts);
    }

    std::vector<AcGePoint2d> clipPts;
    int n = pPoly->numVerts();
    for (int i = 0; i < n; ++i)
    {
        AcGePoint2d p;
       pPoly->getPointAt(i, p);

       clipPts.push_back(p);

    }


    for (const auto& rawCellSegs : cellPolygons)
    {

        auto clipped = clipPolygon(rawCellSegs, clipPts);
        if (clipped.size() < 3) continue;

        AcDbPolyline* pol=new AcDbPolyline();
        for (size_t i = 0; i < clipped.size(); ++i) {
            pol->addVertexAt(static_cast<int>(i), clipped[i]);
        }
        polArr.push_back(pol);
    }

    for (AcDbPolyline* pPoly : polArr)
    {
        if (!pPoly) continue;

        // Проверяем замкнутость
        if (!pPoly->isClosed())
        {
            // Просто выставляем флаг замкнутости
            // AutoCAD сам соединит последнюю и первую вершину
            pPoly->setClosed(true);
        }
    }

}

AcDbObjectId createExtrudedSolidWithCuts(
    AcDbPolyline* outerPoly,                  // внешняя полилиния
    const std::vector<AcDbPolyline*>& holes, // массив вырезов
    double bodyHeight,                        // высота основного тела
    double cutHeight)                         // высота вырезов
{
    if (!outerPoly) return AcDbObjectId::kNull;

    // -----------------------------
    // 1. Создаём основной солид
    // -----------------------------
    NcDbVoidPtrArray curveList;
    curveList.append(outerPoly);

    NcDbVoidPtrArray regions;
    if (Acad::eOk != AcDbRegion::createFromCurves(curveList, regions) || regions.length() == 0)
        return AcDbObjectId::kNull;

    AcDbRegion* pRegion = static_cast<AcDbRegion*>(regions[0]);
    if (!pRegion) return AcDbObjectId::kNull;

    AcDb3dSolid* pSolid = new AcDb3dSolid();
    if (pSolid->extrude(pRegion, bodyHeight, 0) != Acad::eOk)
    {
        delete pSolid;
        delete pRegion;
        return AcDbObjectId::kNull;
    }

    delete pRegion;

    // -----------------------------
    // 2. Вырезаем отверстия
    // -----------------------------
    for (auto* pHole : holes)
    {
        if (!pHole) continue;

        NcDbVoidPtrArray holeCurves;
        holeCurves.append(pHole);

        NcDbVoidPtrArray holeRegions;
        if (Acad::eOk != AcDbRegion::createFromCurves(holeCurves, holeRegions) || holeRegions.length() == 0)
            continue;

        AcDbRegion* pHoleRegion = static_cast<AcDbRegion*>(holeRegions[0]);
        if (!pHoleRegion) continue;

        AcDb3dSolid* pCutSolid = new AcDb3dSolid();
        if (pCutSolid->extrude(pHoleRegion, cutHeight, 0) != Acad::eOk)
        {
            delete pCutSolid;
            delete pHoleRegion;
            continue;
        }

        delete pHoleRegion;

        // Boolean subtract
        if (pSolid->booleanOper(AcDb::kBoolSubtract, pCutSolid) != Acad::eOk)
        {
            delete pCutSolid;
            continue;
        }

        delete pCutSolid;
    }

    // -----------------------------
    // 3. Добавляем в модельное пространство
    // -----------------------------
    AcDbObjectId solidId = AcDbObjectId::kNull;

    AcDbBlockTable* pBT = nullptr;
    acdbHostApplicationServices()->workingDatabase()->getBlockTable(pBT, AcDb::kForRead);

    AcDbBlockTableRecord* pBTR = nullptr;
    pBT->getAt(ACDB_MODEL_SPACE, pBTR, AcDb::kForWrite);
    pBT->close();

    pBTR->appendAcDbEntity(solidId, pSolid);
    pSolid->close();
    pBTR->close();

    return solidId;
}

void creatediagram(double  thick,double height,int vertiesSize)
{
	AcDbObjectId id=selectPoly();

	if (!id)
		return;

    AcDbObjectPointer<AcDbPolyline> pPoly(id, AcDb::kForRead);
    if (pPoly.openStatus() != Nano::eOk)
    {
        return;
    }

    NcDbExtents ext;
    pPoly->getGeomExtents(ext);

    AcGePoint3d minPt = ext.minPoint();
    AcGePoint3d maxPt = ext.maxPoint();

    std::vector<AcGePoint2d> points;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<double> distX(minPt.x, maxPt.x);
    std::uniform_real_distribution<double> distY(minPt.y, maxPt.y);

    int generated = 0;
    while (generated < vertiesSize) {
        AcGePoint2d pt(distX(gen), distY(gen));

        // Проверяем, лежит ли точка внутри полилинии
        if (isPointInsidePolyline(pPoly, pt)) {
            points.push_back(pt);
            generated++;
        }
    }

    double lng  = (maxPt.asPoint2d() - minPt.asPoint2d()).length()*5;

    AcGePoint2d mid=getPolylineCentroid(pPoly);

    int numVerts = pPoly->numVerts();

    for (int i = 0; i < numVerts; ++i) {
        AcGePoint2d pt;
        pPoly->getPointAt(i, pt);
        AcGeVector2d vec = (pt - mid).normal();
        points.push_back(mid + vec * lng);
    }

    //std::vector<AcGeLineSeg2d> edges;
    std::vector<AcDbPolyline*> polArr;
    buildVoronoi(points, pPoly, polArr);

    std::vector<AcDbPolyline*> offsetPolys;
    offsetPolys.reserve(polArr.size());

    double offsetDist = -thick; // отрицательное значение → внутрь

    for (auto* pPoly : polArr)
    {
        AcDbVoidPtrArray offsetCurves;

        if (pPoly->getOffsetCurves(offsetDist, offsetCurves) == Acad::eOk)
        {
            for (int i = 0; i < offsetCurves.length(); ++i)
            {
                AcDbCurve* pCurve = static_cast<AcDbCurve*>(offsetCurves[i]);

                // Проверяем что это действительно полилиния
                AcDbPolyline* pOffsetPoly = AcDbPolyline::cast(pCurve);
                if (pOffsetPoly)
                {
                    offsetPolys.push_back(pOffsetPoly);
                }
                else
                {
                    // Если это не полилиния — удаляем
                    delete pCurve;
                }
            }
        }
    }

    createExtrudedSolidWithCuts(pPoly, offsetPolys, height, height);
  //  addPolyToDatabase(offsetPolys);

   // clipEdgesInsidePolyline(edges, pPoly);

  // addEdgesToDatabase(edges);


}




extern "C" __declspec(dllexport) bool showDialog(HWND parent)
{
    QWinWidget* parentWidget = new QWinWidget(adsw_hwndAcad);
    WoronowDlg dlg(parentWidget);
    if (dlg.exec() == QDialog::Accepted) {
        int thickness = dlg.getThickness();
        int vertices = dlg.getVertices();
        int height = dlg.getHeight();
        selectPoly();
        creatediagram(thickness, height, vertices);
        //qDebug("Создан объект с толщиной %d и %d вершинами", thickness, vertices);
    }

   

    return true;
}


void helloQtModalDlgCmd()
{
    //acutPrintf(L"\nHello, hostQt.dll!\n");

    showDialog(adsw_acadMainWnd());
}

extern "C" __declspec(dllexport) AcRx::AppRetCode
acrxEntryPoint(AcRx::AppMsgCode msg, void* appId)
{
    switch (msg)
    {
    case AcRx::kInitAppMsg:
        acrxDynamicLinker->unlockApplication(appId);
        acrxDynamicLinker->registerAppMDIAware(appId);

        acedRegCmds->addCommand(L"HELLOQT_GROUP",
            L"_HELLOQTMODALDLG",
            L"HELLOQTMODALDLG",
            ACRX_CMD_TRANSPARENT,
            helloQtModalDlgCmd);

        break;

    case AcRx::kUnloadAppMsg:
        acedRegCmds->removeGroup(L"HELLONRX_GROUP");



        break;
    }

    return AcRx::kRetOK;
}