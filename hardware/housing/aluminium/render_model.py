"""Depth-buffered static preview of the exported STEP parts, using VTK offscreen."""
from pathlib import Path
import cadquery as cq,numpy as np,vtk
from vtk.util.numpy_support import numpy_to_vtk,numpy_to_vtkIdTypeArray
H=Path(__file__).resolve().parent;D=H/'draft'
window=vtk.vtkRenderWindow();window.SetOffScreenRendering(1);window.SetSize(1800,1050);window.SetMultiSamples(8)
for view in range(2):
 ren=vtk.vtkRenderer();ren.SetViewport(view/2,0,(view+1)/2,1);ren.SetBackground(.965,.961,.945);window.AddRenderer(ren)
 for name,col,shift in [('lower-tray',(.52,.56,.59),0),('upper-shell',(.77,.79,.80),35 if view else 0),('acrylic-window',(.07,.10,.12),17 if view else 0)]:
  s=cq.importers.importStep(str(D/(name+'.step'))).val();vertices,triangles=s.tessellate(.1,.1);vs=np.array([v.toTuple() for v in vertices]);vs[:,2]+=shift;tri=np.array(triangles,dtype=np.int64)
  points=vtk.vtkPoints();points.SetData(numpy_to_vtk(vs,deep=True));cells=vtk.vtkCellArray();cells.SetCells(len(tri),numpy_to_vtkIdTypeArray(np.column_stack([np.full(len(tri),3),tri]).ravel(),deep=True))
  poly=vtk.vtkPolyData();poly.SetPoints(points);poly.SetPolys(cells);norm=vtk.vtkPolyDataNormals();norm.SetInputData(poly);norm.ComputePointNormalsOn();norm.SetFeatureAngle(35);norm.Update();mapper=vtk.vtkPolyDataMapper();mapper.SetInputConnection(norm.GetOutputPort());actor=vtk.vtkActor();actor.SetMapper(mapper);actor.GetProperty().SetColor(*col);actor.GetProperty().SetAmbient(.3);actor.GetProperty().SetDiffuse(.7);actor.GetProperty().SetSpecular(.15);actor.GetProperty().SetSpecularPower(25);ren.AddActor(actor)
 camera=ren.GetActiveCamera();camera.SetPosition(350,-380,310);camera.SetFocalPoint(111,-8,24 if view else 10);camera.SetViewUp(0,0,1);camera.ParallelProjectionOn();camera.SetParallelScale(175);ren.ResetCameraClippingRange()
 title=vtk.vtkTextActor();title.SetInput('Exploded shell and window' if view else 'Assembled formed geometry');title.GetTextProperty().SetFontSize(23);title.GetTextProperty().SetColor(.12,.14,.16);title.GetPositionCoordinate().SetCoordinateSystemToNormalizedViewport();title.SetPosition(.05,.92);ren.AddActor2D(title)
 foot=vtk.vtkTextActor();foot.SetInput('TOERN revJ A02 | ENGINEERING DRAFT\nActual STEP geometry; hardware, matrix carrier, knobs and feet omitted.');foot.GetTextProperty().SetFontSize(16);foot.GetTextProperty().SetColor(.2,.22,.24);foot.GetPositionCoordinate().SetCoordinateSystemToNormalizedViewport();foot.SetPosition(.045,.035);ren.AddActor2D(foot)
window.Render();image=vtk.vtkWindowToImageFilter();image.SetInput(window);image.Update();writer=vtk.vtkPNGWriter();writer.SetFileName(str(D/'formed-model-preview.png'));writer.SetInputConnection(image.GetOutputPort());writer.Write();window.Finalize();print('Rendered STEP geometry with offscreen depth buffer.')
