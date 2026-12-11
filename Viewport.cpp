#include "Viewport.h"
#include "shapes.h"
#include <qpushbutton.h>
#include <QMenu>
#include <QFontMetricsF>
#include <QPainter>
#include <unordered_map>
#include <unordered_set>

Viewport::Viewport(QWidget *parent)
	: QOpenGLWidget(parent)
{
	QSurfaceFormat format;
	format.setVersion(4, 6);
	format.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
	format.setRenderableType(QSurfaceFormat::OpenGL);
	format.setProfile(QSurfaceFormat::CoreProfile);
	format.setRedBufferSize(8);
	format.setBlueBufferSize(8);
	format.setGreenBufferSize(8);
	format.setAlphaBufferSize(8);
	format.setDepthBufferSize(24);
	format.setStencilBufferSize(0);
	format.setSamples(0);
	setFormat(format);

	// Element Buttons
	elementButtons[0] = new QPushButton(QIcon("assets/icons/vertex.svg"), "", this);
	elementButtons[1] = new QPushButton(QIcon("assets/icons/edge.svg"), "", this);
	elementButtons[2] = new QPushButton(QIcon("assets/icons/face.svg"), "", this);
	elementButtons[3] = new QPushButton(QIcon("assets/icons/object.svg"), "", this);

	elementButtons[0]->setToolTip("<b> Vertex Selection </b> <br> '1' Key Shortcut");
	elementButtons[1]->setToolTip("<b> Edge Selection </b> <br> '2' Key Shortcut");
	elementButtons[2]->setToolTip("<b> Face Selection </b> <br> '3' Key Shortcut");
	elementButtons[3]->setToolTip("<b> Object Selection </b> <br> '4' Key Shortcut");

	QObject::connect(elementButtons[0], &QPushButton::released, this, &Viewport::setElementVertex);
	QObject::connect(elementButtons[1], &QPushButton::released, this, &Viewport::setElementEdge);
	QObject::connect(elementButtons[2], &QPushButton::released, this, &Viewport::setElementFace);
	QObject::connect(elementButtons[3], &QPushButton::released, this, &Viewport::setElementObject);


	for (int i = 0; i < 4; ++i) {
		elementButtons[i]->setIconSize(QSize(64, 64));
		elementButtons[i]->setFixedWidth(64);
		elementButtons[i]->setFixedHeight(64);
		elementButtons[i]->setAutoExclusive(true);
		elementButtons[i]->setCheckable(true);
		elementButtons[i]->setStyleSheet("QPushButton { background-color: #646464; color: white; } QPushButton:checked { background-color: red; }");
	}

	elementButtons[3]->setChecked(true);

	// Right Click Panel Actions

	menu = new ViewportMenu(this);

	// Set Default Settings & Load Default Cube

	scene.NewMesh("Cube")->load(CUBE_VERTICES, CUBE_FACES);

	selectionManager.setActiveElement(OBJECT, scene);
	setMouseTracking(true);

	knifeOverlay = new OverlayWidget(this);
	knifeOverlay->draw = [this](QPainter& painter) {
		if (actionParams.action == LOOPCUT) { drawLoopCutOverlay(painter); }
		else { drawKnifeOverlay(painter); }
	};
	knifeOverlay->hide();

	// AI-generated code: Draws a mouse-transparent border overlay separating the four simple-mode quadrants.
	simpleModeBorderOverlay = new OverlayWidget(this);
	simpleModeBorderOverlay->draw = [this](QPainter& painter) {
		QPen borderPen(QColor(210, 210, 210, 200));
		borderPen.setWidth(2);
		painter.setPen(borderPen);

		const qreal right = width() - 1.0;
		const qreal bottom = height() - 1.0;
		const qreal centerX = width() / 2.0;
		const qreal centerY = height() / 2.0;
		painter.drawRect(QRectF(1.0, 1.0, right - 1.0, bottom - 1.0));
		painter.drawLine(QPointF(centerX, 1.0), QPointF(centerX, bottom));
		painter.drawLine(QPointF(1.0, centerY), QPointF(right, centerY));
	};
	simpleModeBorderOverlay->hide();

	const QString labelText[4] = { "Front (+X)", "Perspective", "Top (+Y)", "Side (+Z)" };
	for (int i = 0; i < 4; ++i) {
		simpleModeLabels[i] = new QPushButton(labelText[i], this);
		simpleModeLabels[i]->setFocusPolicy(Qt::NoFocus);
		simpleModeLabels[i]->setStyleSheet(
			"QPushButton { color: white; background-color: rgba(0, 0, 0, 160); border: none; "
			"padding: 4px 8px; border-radius: 3px; font-weight: bold; } "
			"QPushButton:hover { background-color: rgba(70, 70, 70, 210); } "
			"QPushButton:pressed { background-color: rgba(100, 100, 100, 230); }"
		);
		simpleModeLabels[i]->adjustSize();
		simpleModeLabels[i]->hide();
	}

	simpleModeLabels[1]->setAttribute(Qt::WA_TransparentForMouseEvents);
	for (int index : { 0, 2, 3 }) {
		simpleModeLabels[index]->setCursor(Qt::PointingHandCursor);
		simpleModeLabels[index]->setToolTip("Click to view the opposite side");
	}
	QObject::connect(simpleModeLabels[0], &QPushButton::clicked, this, [this]() { toggleSimpleModeAxisView(0); });
	QObject::connect(simpleModeLabels[2], &QPushButton::clicked, this, [this]() { toggleSimpleModeAxisView(1); });
	QObject::connect(simpleModeLabels[3], &QPushButton::clicked, this, [this]() { toggleSimpleModeAxisView(2); });
}

Viewport::~Viewport()
{}

// ---------------------------------------------------------------------------------------------
// Core OpenGL ---------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

void Viewport::initializeGL() {
	if (initGlew) {
		GLenum error = glewInit();
		if (error != GLEW_OK) {
			std::cout << "Failed to initialize glew: " << glewGetErrorString(error) << std::endl;
			return;
		}
		initGlew = false;
	}

	const GLubyte* version = glGetString(GL_VERSION);
	std::cout << "OpenGL Version: " << version << std::endl;

	makeCurrent();

	bool success = renderer.Initialize(defaultFramebufferObject());

	if (!success) {
		std::cout << "Failed to initialize renderer" << std::endl;
		this->close();
		return;
	}

	// Settings made before GL existed (startup colors) only partly reached the renderer.
	applyDisplaySettings();

	renderer.setCameraPosition(Vec3f(5.0f, 0.0f, 0.0f));
	renderer.SetScene(scene);
	renderer.UpdateGeometry();
	renderer.UpdateTransforms();
	renderer.UpdateSelection(selectionManager);

	updateGizmos();

	QImage pivotImg("assets/icons/pivot.png");
	if (pivotImg.isNull()) { 
		std::cout << "Couldn't load pivot icon. Using default instead." << std::endl;
		iconRenderer.Initialize(7, nullptr, 0, 0);
	}
	else {
		bool r = pivotImg.reinterpretAsFormat(QImage::Format::Format_RGBA8888);
		pivotImg.flip();
		iconRenderer.Initialize(7, pivotImg.constBits(), pivotImg.width(), pivotImg.height(), GL_BGRA);
	}

	if (!imageRenderer.Initialize(8)) {
		std::cout << "Failed to initialize image renderer" << std::endl;
	}

}

// ---------------------------------------------------------------------------------------------
// Signal Helpers ------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

void Viewport::emitPrimarySelectionPosChanged() {
	if (selectionManager.meshCount() != 1) { return; }

	if (selectionManager.getActiveElement() == VERTEX) {
		const SelectionItem& item = selectionManager.getSelectedItems()[0];
		Vec3f pos = scene[item.meshId]->GetVertexPosition(item.componentId);
		pos = scene[item.meshId]->LocalPosToWorldPos(pos);
		emit primarySelectionPosChanged(pos);
	}
	else if (selectionManager.getActiveElement() == OBJECT) {
		const SelectionItem& item = selectionManager.getSelectedItems()[0];
		Vec3f pos(0.0f);
		if (item.isReferenceImage()) {
			const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			if (!image) { return; }
			pos = image->position;
		}
		else {
			pos = scene[item.meshId]->Pos();
		}
		emit primarySelectionPosChanged(pos);
	}
}

void Viewport::emitPrimarySelectionScaleChanged() {
	if (selectionManager.meshCount() != 1 || selectionManager.getActiveElement() != OBJECT) { return; }

	const SelectionItem& item = selectionManager.getSelectedItems()[0];
	Vec3f scale(1.0f);
	if (item.isReferenceImage()) {
		const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
		if (!image) { return; }
		scale = image->scale;
	}
	else {
		scale = scene[item.meshId]->Scale();
	}
	emit primarySelectionScaleChanged(scale);
}

void Viewport::emitPrimarySelectionRotChanged() {
	if (selectionManager.meshCount() != 1 || selectionManager.getActiveElement() != OBJECT) { return; }

	const SelectionItem& item = selectionManager.getSelectedItems()[0];
	Vec3f rot(0.0f);
	if (item.isReferenceImage()) {
		const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
		if (!image) { return; }
		rot = image->rotation;
	}
	else {
		rot = scene[item.meshId]->Rot();
	}
	emit primarySelectionRotChanged(rot);
}

void Viewport::emitSelectionChanged() {
	bool primSelect = selectionManager.meshCount() == 1;
	bool isNotVertex = selectionManager.getActiveElement() != VERTEX;

	if (isNotVertex) {
		emit primarySelectionChanged(primSelect);
	}
	else {
		emit primarySelectionChanged(primSelect && selectionManager.itemCount() == 1);
	}

	emit enableNonVertexSpinners(primSelect && isNotVertex);

	emitPrimarySelectionPosChanged();
	emitPrimarySelectionScaleChanged();
	emitPrimarySelectionRotChanged();
}

// ---------------------------------------------------------------------------------------------
// Event Handlers ------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

void Viewport::controllerToMousePress(QMouseEvent* event) {
	mousePressEvent(event);
}

void Viewport::mousePressEvent(QMouseEvent* event) {
	QOpenGLWidget::mousePressEvent(event);

	if (actionParams.action == EXTRUDE && actionParams.stage == 1) {
		actionParams.stage = 0;
		actionParams.ClearActionDirs();
		actionParams.ClearElements();
		// The second click is the commit point of an edge/vertex extrude.
		closeMouseStep();
		// Its release can still change the selection, which is a step of its own.
		if (event->button() & Qt::LeftButton) {
			leftButtonDown = true;
			openMouseStep();
		}
		return;
	}

	// Only accept event if the left mouse button is clicked
	if (!(event->button() & Qt::LeftButton)) {
		return;
	}

	leftButtonDown = true;
	openMouseStep();

	// Accept the event and make the OpenGL context current in case the renderer needs it for selection behavior
	event->accept();
	makeCurrent();

	// An edge choice belongs to one mouse drag.  Do not carry a previously
	// chosen half-edge into the next drag (or into a changed selection).
	edgeDragEdges.clear();
	edgeDragDistances.clear();

	// Retrieve the current logical (not physical) pixel position
	Vec2f pos(event->position().x(), this->height() - 1.0f - event->position().y());

	// Update MouseAction struct
	mouseAction.MousePress(pos.x, pos.y, this->width(), this->height());

#ifdef CGAL_AVAILABLE
	// AI-generated
	if (actionParams.action == ROOF_EXTRUDE) {
		actionParams.stage = 0;
		actionParams.ClearActionDirs();
		actionParams.ClearElements();
	}
#endif

	// Capture an axis on press. The gizmo moves while it is being dragged,
	// so looking up the ID on release would lose the original constraint.
	const Vec2u displayPixel = displayPixelFromLogical(pos);
	const Vec2u pixel = physicalPixelFromLogical(pos);
	const uint x = pixel.x;
	const uint y = pixel.y;
	const Vec3u ids = renderer.GizmoSelectionIds(x, y);
	const bool activeGizmo =
		(actionParams.action == TRANSLATE_AXIS && (ids.y == 0 || ids.y == 4)) ||
		(actionParams.action == SCALE && (ids.y == 1 || ids.y == 4)) ||
		(actionParams.action == ROTATE && (ids.y == 2 || ids.y == 4));
	const bool translationAxisAllowed = !simpleMode || actionParams.action != TRANSLATE_AXIS ||
		simpleModeRenderer.AllowsTranslationAxis(displayPixel, ids.z);
	const bool gizmoHit = translationAxisAllowed &&
		ids.x == GIZMO_IDENTIFIER && activeGizmo &&
		((ids.y == 4 && ids.z == 3) || ids.z < 3);
	draggingGizmo = gizmoHit;
	draggedGizmoAxis = gizmoHit ? ids.z : MAX_UINT;
	draggedRotationAxis = Vec3f(0.0f);
	if (gizmoHit && actionParams.action == ROTATE && ids.z < 3) {
		Vec3f localAxis(0.0f);
		if (ids.z == 0) localAxis.x = 1.0f;
		else if (ids.z == 1) localAxis.y = 1.0f;
		else if (ids.z == 2) localAxis.z = 1.0f;
		draggedRotationAxis = getGizmoRotation() * localAxis;
		draggedRotationAxis.Normalize();
	}
}

void Viewport::controllerToMouseDoubleClick(QMouseEvent* event) {
	mouseDoubleClickEvent(event);
}

void Viewport::mouseDoubleClickEvent(QMouseEvent* event) {
	this->setFocusPolicy(Qt::ClickFocus);
	// The second click of a quick double click is a knife point (added on release), not a deselect
	if (actionParams.action == KNIFE) { event->accept(); return; }
	// Qt sends this instead of a second press. Its release still selects, so a left double
	// click is one step from here to the release, like any other click.
	const bool left = event->button() & Qt::LeftButton;
	if (left) {
		leftButtonDown = true;
		openMouseStep();
	}
	StepScope step(this, "Select");
	if (actionParams.action == MERGE) {
		mergeFirstVertex.reset();
	}
	selectionManager.clearSelection();
	emit selectionChanged(-1);
	renderer.UpdateSelection(selectionManager);
	updateGizmos();
	update();

	emit primarySelectionChanged(false);
}

void Viewport::controllerToMouseRelease(QMouseEvent* event) {
	mouseReleaseEvent(event);
}

void Viewport::mouseReleaseEvent(QMouseEvent* event) {
	this->setFocusPolicy(Qt::ClickFocus);
	QOpenGLWidget::mouseReleaseEvent(event);

	// Only accept event if the left mouse button is clicked
	if (!(event->button() & Qt::LeftButton)) { return; }
	leftButtonDown = false;

	// Accept the event and make the OpenGL context current in case the renderer needs it for selection behavior
	event->accept();
	makeCurrent();

	// Retrieve the current logical (not physical) pixel position
	Vec2f pos(event->position().x(), this->height() - 1.0f - event->position().y());

	// A click (not a camera drag) adds a point to the cut
	if (actionParams.action == KNIFE) {
		if (!mouseAction.dragged) {
			knifeCursor = knifeToNdc(event->position());
			knifeHasCursor = true;
			knifePath.push_back(knifeCursor);
			knifeRecompute();
		}
		closeMouseStep();
		update();
		return;
	}

#ifdef CGAL_AVAILABLE
	if (actionParams.action == INSET && insetter) {
		float factor = (mouseAction.mouseDragPosUV - mouseAction.mouseDragStartPosUV).Length();
		factor = std::min(factor, 0.25f) / 0.25f;

		insetter->EndInset(factor);

		renderer.UpdateGeometry();

		delete insetter;
		insetter = nullptr;

		// Commit point of the inset drag.
		closeMouseStep();
		update();

		return;
	}

	// Ai-generated
	else if (actionParams.action == ROOF_EXTRUDE) {
		actionParams.stage = 0;
		actionParams.ClearActionDirs();
		actionParams.ClearElements();
	}

#endif

	if (actionParams.action == EXTRUDE && actionParams.stage == 1) {
		if (!beveler || actionParams.mesh >= scene.MeshCount()) {
			actionParams.stage = 0;
			closeMouseStep();
			return;
		}
		actionParams.elements.clear();

		Element elementType = selectionManager.getActiveElement();
		if (elementType == OBJECT) { elementType = EDGE; }

		if (elementType == EDGE) { beveler->ExtrudeBeveledEdges(actionParams.elements); }
		else { beveler->ExtrudeBeveledVertices(actionParams.elements); }
		
		uint mesh = actionParams.mesh;
		selectionManager.clearSelection();
		emit selectionChanged(-1);

		initActionDirsToElementNormals(elementType, mesh);

		mouseAction.MousePress(pos.x, pos.y, this->width(), this->height());
		renderer.UpdateGeometry();
		renderer.UpdateSelection(selectionManager);
		update();
		// The step stays open: the extrude commits on the next click.
		return;
	}
	else {
		actionParams.ClearActionDirs();
		actionParams.ClearElements();
	}

	// Retrieve selection ids from corresponding physical pixel and print them
	const Vec2u pixel = physicalPixelFromLogical(pos);
	Vec2u ids = renderer.SelectionIds(selectionManager.getActiveElement(), pixel.x, pixel.y);

	const bool gizmoDragWasCaptured = draggingGizmo;
	if (!gizmoDragWasCaptured && !mouseAction.dragged) {
		if (selectionManager.getActiveElement() == OBJECT) {
			const uint imageId = imageRenderer.ImageIdAt(pixel.x, pixel.y);
			const ReferenceImage* image = scene.FindReferenceImage(imageId);
			if (image && image->visible && !image->locked &&
				referenceTextureIndices.find(imageId) != referenceTextureIndices.end()) {
				handleSelection(SelectionItem::ReferenceImage(imageId));
				closeMouseStep();
				return;
			}
		}
	}

	// An axis click is a gizmo interaction, not a mesh selection. The axis
	// was captured on press and must remain captured even if the cursor moved.
	if (!gizmoDragWasCaptured) {
		// Only process selection if the mouse was clicked, not dragged.
		// Also make sure the selection is valid (not background).
		if (!mouseAction.dragged) {
			if (actionParams.action == MERGE) {
				handleMergeVertexClick(ids);
			}
			else if (actionParams.action == COLLAPSE) {
				handleCollapseEdgeClick(ids);
			}
			else if (actionParams.action == DISSOLVE) {
				handleDissolveEdgeClick(ids);
			}
			else if (actionParams.action == LOOPCUT) {
				handleLoopCutClick(ids);
			}
			else {
				handleSelection(ids);
			}
		}

		// Print selection ids.
		std::cout << "Object Id: " << ids.x << std::endl;
		std::cout << "Element Id: " << ids.y << std::endl;
	}

	draggingGizmo = false;
	draggedGizmoAxis = MAX_UINT;
	draggedRotationAxis = Vec3f(0.0f);
	updateGizmos();

	// Commit point for drags and clicks.
	closeMouseStep();

	// A captured gizmo click does not change selection or hover state, so it
	// does not need another repaint on release.
	if (!gizmoDragWasCaptured) {
		update();
	}
}

void Viewport::mouseMoveEvent(QMouseEvent* event) {
	// Accept the event and make the OpenGL context current for renderer.
	event->accept();
	makeCurrent();

	const Vec2f pos(event->position().x(), this->height() - 1.0f - event->position().y());

	// AI-generated Line: Separates passive hover tracking from active drag handling
	// so enabling Qt mouse tracking does not turn ordinary movement into camera movement.
	const bool dragging = event->buttons() & Qt::LeftButton;

	// With mouse tracking enabled, mouseMoveEvent also runs without a button
	// pressed. Hovering must not be interpreted as a camera drag.
	if (dragging) {
		mouseDragEvent(pos);
		return;
	}

	if (actionParams.action == KNIFE) {
		knifeCursor = knifeToNdc(event->position());
		knifeHasCursor = true;
		knifeRecompute();
		update();
		return;
	}

	if (actionParams.action == EXTRUDE && actionParams.stage == 1) {
		mouseAction.StartMouseDragStep(pos.x, pos.y, this->width(), this->height());
		translateActionElements();
		mouseAction.EndMouseDragStep();
		renderer.UpdateGeometry();
		update();
		return;
	}

	// Update hover visuals.
	const bool hoverChanged = updateHoverVisual(pos);
	if (actionParams.action == LOOPCUT && hoverChanged) {
		loopCutUpdatePreview(Vec2u(hoveredSelectionIds.x, hoveredSelectionIds.y));
	}
	if (hoverChanged) { update(); }

	return;
}

void Viewport::controllerToMouseDrag(const Vec2f& pos) {
	mouseDragEvent(pos);
}

void Viewport::mouseDragEvent(const Vec2f& pos) {
	// Update MouseAction struct
	mouseAction.StartMouseDragStep(pos.x, pos.y, this->width(), this->height());

	// Perform drag action
	bool actionPerformed = false;

	// Later we'll want to not update render buffers for simple transforms like object level scale, rotate, and translate.
	// We'll do this with a buffer containing objects' model transformations in the shader & renderer
	//bool updateRenderBuffers = true;

	switch (actionParams.action) {
	case TRANSLATE_OUT:
		actionPerformed = translateOutDrag();
		if (actionPerformed) { emitPrimarySelectionPosChanged(); }
		break;
	// Old code - currently doesn't do anything
	case TRANSLATE_FREE:
		actionPerformed = translateFreeDrag();
		if (actionPerformed) { emitPrimarySelectionPosChanged(); }
		break;
	case TRANSLATE_EDGE:
		actionPerformed = translateEdgeDrag();
		if (actionPerformed) { emitPrimarySelectionPosChanged(); }
		break;
	case TRANSLATE_AXIS:
		actionPerformed = translateGizmoDrag();
		if (actionPerformed) { emitPrimarySelectionPosChanged(); }
		break;
	case SCALE:
		actionPerformed = scaleGizmoDrag();
		if (actionPerformed) { emitPrimarySelectionScaleChanged(); }
		break;
	case ROTATE:
		actionPerformed = rotateGizmoDrag();
		if (actionPerformed) { emitPrimarySelectionRotChanged(); }
		break;
	case EXTRUDE:
		actionPerformed = extrudeDrag();
		break;
	case BEVEL:
		actionPerformed = bevelDrag();
		break;
	case INSET:
		actionPerformed = insetDrag();
		break;
	case ROOF_EXTRUDE:
		actionPerformed = roofExtrudeDrag();
		break;
	default:
		//updateRenderBuffers = false;
		break;
	}

	// If no action performed and no gizmo was captured, move the camera. A
	// captured gizmo must keep ownership of the drag even when its projected
	// axis is degenerate from the current camera angle.
	// AI-generated code: Camera navigation belongs only to simple mode's perspective quadrant.
	const bool perspectiveNavigation = !simpleMode ||
		simpleModeRenderer.IsPerspectivePixel(displayPixelFromLogical(pos));
	if (!actionPerformed && !draggingGizmo && perspectiveNavigation) {
		renderer.mouseDrag(mouseAction.mouseDragChange);
		if (renderer.GetActiveCamType() == CameraType::FREE) {
			emit primaryCamParamChanged(renderer.getPrimaryCamParam());
		}
		knifeRecompute(); // the path stays put on the screen, so what it hits changes
	}

	updateGizmos();

	// Update MouseAction struct
	mouseAction.EndMouseDragStep();

	update();
}

void Viewport::wheelEvent(QWheelEvent* event) {
	// Accept event and get change in wheel
	event->accept();
	const Vec2f pos(event->position().x(), this->height() - 1.0f - event->position().y());
	// AI-generated code: Prevents orthographic quadrants from changing the perspective camera.
	if (simpleMode && !simpleModeRenderer.IsPerspectivePixel(displayPixelFromLogical(pos))) {
		return;
	}
	QPoint change = event->angleDelta();

	// Convert change in wheel to change in camera
	Vec2f camChange(change.x(), change.y());
	const float SCALE = 0.025f;
	camChange *= SCALE;

	// Update renderer and viewport
	renderer.mouseWheel(camChange.x, camChange.y);

	if (renderer.GetActiveCamType() == CameraType::FREE) {
		emit primaryCamParamChanged(renderer.getPrimaryCamParam());
	}

	knifeRecompute();

	update();
}

void Viewport::resizeEvent(QResizeEvent* event) {
	QOpenGLWidget::resizeEvent(event);

	const int X_PADDING = 5;
	const int Y_PADDING = 5;

	for (int i = 0; i < 4; ++i) {
		int x = Y_PADDING * (i + 1) + 64 * i;
		int y = this->height() - 1 - Y_PADDING - 64;
		elementButtons[i]->move(x, y);
	}

	updateSimpleModeLabels();
}

void Viewport::updateSimpleModeLabels() {
	const int rightX = width() / 2 + 8;
	const int bottomY = height() / 2 + 8;
	const QPoint positions[4] = {
		QPoint(8, 8),
		QPoint(rightX, 8),
		QPoint(8, bottomY),
		QPoint(rightX, bottomY)
	};

	for (int i = 0; i < 4; ++i) {
		simpleModeLabels[i]->move(positions[i]);
		simpleModeLabels[i]->setVisible(simpleMode);
		if (simpleMode) { simpleModeLabels[i]->raise(); }
	}
}

void Viewport::toggleSimpleModeAxisView(uint axisIndex) {
	simpleModeRenderer.ToggleAxisView(axisIndex);
	const bool negated = simpleModeRenderer.AxisViewNegated(axisIndex);

	switch (axisIndex) {
	case 0: simpleModeLabels[0]->setText(negated ? "Back (-X)" : "Front (+X)"); break;
	case 1: simpleModeLabels[2]->setText(negated ? "Bottom (-Y)" : "Top (+Y)"); break;
	case 2: simpleModeLabels[3]->setText(negated ? "Opposite Side (-Z)" : "Side (+Z)"); break;
	default: return;
	}

	const int labelIndex = axisIndex == 0 ? 0 : static_cast<int>(axisIndex + 1);
	simpleModeLabels[labelIndex]->adjustSize();
	updateSimpleModeLabels();
	update();
}

void Viewport::leaveEvent(QEvent* event) {
	event->accept();
	const bool gizmoChanged = hoveredGizmoAxis != MAX_UINT;
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	hoveredGizmoAxis = MAX_UINT;
	renderer.ClearHover();
	loopCutClearPreview();
	if (gizmoChanged) updateGizmos();
	update();
}

void Viewport::controllerToContextMenu(QContextMenuEvent* event) {
	contextMenuEvent(event);
}

void Viewport::contextMenuEvent(QContextMenuEvent* event) {
	if (!(event->reason() == QContextMenuEvent::Mouse)) { 
		event->ignore();
		return; 
	}

	event->accept();

	menuPos.Set(float(event->pos().x()), float(this->height() - event->pos().y()) - 1.0f);
	menu->exec(event->globalPos());
}

// ---------------------------------------------------------------------------------------------
// Misc. Helpers -------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

void Viewport::setAction(Action action) {
	StepScope step(this, "Select");
	// Leaving extrude while it waits for its second click keeps the extrusion, as before;
	// it is recorded as a finished step.
	if (actionParams.action == EXTRUDE && action != EXTRUDE && actionParams.stage == 1) {
		actionParams.stage = 0;
		actionParams.ClearActionDirs();
		actionParams.ClearElements();
		closeMouseStep();
	}
	if (actionParams.action == KNIFE && action != KNIFE) { knifeFinish(); }
	if (actionParams.action == LOOPCUT && action != LOOPCUT) { loopCutClearPreview(); }
	if ((actionParams.action == MERGE && action != MERGE) ||
		(actionParams.action == COLLAPSE && action != COLLAPSE) ||
		(actionParams.action == DISSOLVE && action != DISSOLVE) ||
		(actionParams.action == LOOPCUT && action != LOOPCUT)) {
		if (actionParams.action == MERGE) {
			mergeFirstVertex.reset();
		}
		selectionManager.clearSelection();
		emit selectionChanged(-1);
		enableAllElements();
	}

	actionParams.action = action;
	// The toolbar's "Free" mode uses TRANSLATE_AXIS so it can display the
	// active translation gizmo. Both free-translation actions allow every
	// element type, including objects.
	if (action == TRANSLATE_FREE || action == TRANSLATE_AXIS) {
		enableAllElements();
	}

	else if (action == ROTATE) {
		disableAllElements();
		enableElementObject();
	}
	
	else if (action == SCALE) {
		enableAllElements();
		disableElementVertex();
	}

	else if (action == TRANSLATE_OUT) {
		enableAllElements();
		disableElementObject();
	}

	else if (action == TRANSLATE_EDGE) {
		disableAllElements();
		enableElementVertex();
	}

	else if (action == EXTRUDE) {
		enableAllElements();
		disableElementVertex();
	}

	if (action == MERGE) {
		disableAllElements();
		enableElementVertex();
	}
	else if (action == DISSOLVE || action == COLLAPSE || action == LOOPCUT) {
		disableAllElements();
		enableElementEdge();
	}
	if (action == KNIFE) {
		enableAllElements();
		knifeBegin();
	}

	if (action == INSET || action == ROOF_EXTRUDE) {
		disableAllElements();
		enableElementFace();
	}

	if (action == CONSTRUCT) {
		disableAllElements();
		enableElementObject();
	}

	hoveredGizmoAxis = MAX_UINT;
	draggingGizmo = false;
	draggedGizmoAxis = MAX_UINT;
	draggedRotationAxis = Vec3f(0.0f);
	if (renderer.Initialized()) {
		updateGizmos();
		update();
	}
}

// ---------------------------------------------------------------------------------------------
// Selection -----------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------


void Viewport::handleMergeVertexClick(const Vec2u& selectionIds) {
	// SelectionIds() returns a zero-based mesh ID and local vertex ID.
	if (selectionIds.x == MAX_UINT || selectionIds.y == MAX_UINT) {
		return;
	}

	const uint meshId = selectionIds.x;
	const uint vertexId = selectionIds.y;
	if (meshId >= scene.MeshCount() || vertexId >= scene[meshId]->VertexCount()) {
		return;
	}

	const SelectionItem clicked{ meshId, vertexId };
	std::cout << "Merge mode vertex clicked: mesh " << meshId
		<< ", vertex " << vertexId << std::endl;

	if (!mergeFirstVertex.has_value()) {
		mergeFirstVertex = clicked;
		selectionManager.clearSelection();
		selectionManager.addSelection(clicked);
		renderer.UpdateSelection(selectionManager);
		renderer.ClearHover();
		emitSelectionChanged();
		update();
		return;
	}

	const SelectionItem source = *mergeFirstVertex;
	if (source == clicked) {
		std::cout << "Merge rejected: choose a different target vertex." << std::endl;
		return;
	}
	if (source.meshId != clicked.meshId) {
		std::cout << "Merge rejected: both vertices must belong to the same mesh." << std::endl;
		return;
	}

	touchMesh(clicked.meshId);
	if (!scene[clicked.meshId]->MergeVertices(source.componentId, clicked.componentId)) {
		std::cout << "Merge rejected: the result would have invalid topology." << std::endl;
		return;
	}

	labelStep("Merge Vertices");
	std::cout << "Merged vertex " << source.componentId << " into vertex "
		<< clicked.componentId << " on mesh " << clicked.meshId << std::endl;
	mergeFirstVertex.reset();
	selectionManager.clearSelection();
	renderer.UpdateGeometry();
	renderer.UpdateSelection(selectionManager);
	renderer.ClearHover();
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	emitSelectionChanged();
	update();
}

void Viewport::handleCollapseEdgeClick(const Vec2u& selectionIds) {
	// SelectionIds() returns a zero-based mesh ID and local edge ID.
	if (selectionIds.x == MAX_UINT || selectionIds.y == MAX_UINT) {
		return;
	}

	const uint meshId = selectionIds.x;
	const uint edgeId = selectionIds.y;
	if (meshId >= scene.MeshCount() || edgeId >= scene[meshId]->EdgeCount()) {
		return;
	}

	std::cout << "Collapse mode edge clicked: mesh " << meshId
		<< ", edge " << edgeId << std::endl;

	touchMesh(meshId);
	if (!scene[meshId]->CollapseEdge(edgeId)) {
		std::cout << "Edge collapse rejected: the result would have invalid or open topology."
			<< std::endl;
		return;
	}

	labelStep("Collapse Edge");
	std::cout << "Collapsed edge " << edgeId << " on mesh " << meshId << std::endl;
	selectionManager.clearSelection();
	renderer.UpdateGeometry();
	renderer.UpdateSelection(selectionManager);
	renderer.ClearHover();
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	emitSelectionChanged();
	update();
}

void Viewport::handleDissolveEdgeClick(const Vec2u& selectionIds) {
	// SelectionIds() returns a zero-based mesh ID and local edge ID.
	if (selectionIds.x == MAX_UINT || selectionIds.y == MAX_UINT) {
		return;
	}

	const uint meshId = selectionIds.x;
	const uint edgeId = selectionIds.y;
	if (meshId >= scene.MeshCount() || edgeId >= scene[meshId]->EdgeCount()) {
		return;
	}

	std::cout << "Dissolve mode edge clicked: mesh " << meshId
		<< ", edge " << edgeId << std::endl;

	touchMesh(meshId);
	if (!scene[meshId]->DissolveEdge(edgeId)) {
		std::cout << "Dissolve rejected: choose an interior edge with valid topology."
			<< std::endl;
		return;
	}

	labelStep("Dissolve Edge");
	std::cout << "Dissolved edge " << edgeId << " on mesh " << meshId << std::endl;
	selectionManager.clearSelection();
	renderer.UpdateGeometry();
	renderer.UpdateSelection(selectionManager);
	renderer.ClearHover();
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	emitSelectionChanged();
	update();
}

void Viewport::handleSelection(const Vec2u& selectionIds) {
	handleSelection(createSelectionItem(selectionIds));
}

void Viewport::handleSelection(const SelectionItem& item) {
	// Mesh and reference-image picks use the same selection manager path.

	if (!item.isValid()) {
		// Clicking the background is a deselection. Keep the renderer and
		// gizmo in sync when the last selected item is removed.
		if (!selectionManager.getSelectedItems().empty()) {
			selectionManager.clearSelection();
			emit selectionChanged(-1);
			renderer.UpdateSelection(selectionManager);
			updateGizmos();
			emitSelectionChanged();
			update();
		}
		return;
	}

	selectionManager.processSelection(item);

	// Tell the renderer to update the selection visuals.
	renderer.UpdateSelection(selectionManager);
	for (SelectionItem item : selectionManager.getSelectedItems()) {
		emit selectionChanged(item.meshId);
	}
	updateGizmos();

	emitSelectionChanged();
	update();
}

Element Viewport::getActiveElement() {
	return selectionManager.getActiveElement();
}

void Viewport::setActiveElement(Element element) {
	StepScope step(this, "Select");
	selectionManager.setActiveElement(element, scene);

	if (element == VERTEX) {
		if (!renderer.ShowVertices()) { renderer.ShowVertices(true); }
	}
	else {
		renderer.ShowVertices(displaySettings.verticesAlwaysVisible);
	}

	// Changing element mode clears the selection in SelectionManager. Push the
	// empty selection to the renderer immediately so the old highlight vanishes.
	//renderer.UpdateHover(Vec3u(0u), element, scene);
	renderer.UpdateSelection(selectionManager);
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	hoveredGizmoAxis = MAX_UINT;
	draggingGizmo = false;
	draggedGizmoAxis = MAX_UINT;
	renderer.ClearHover();
	updateGizmos();
	update();

	emit primarySelectionChanged(false);
}



void Viewport::setSelection(int meshID) {
	StepScope step(this, "Select");
	selectionManager.clearSelection();
	selectionManager.selectMesh(meshID);
	renderer.UpdateSelection(selectionManager);
	updateGizmos();
	update();
}

void Viewport::addSelection(int meshID) {
	StepScope step(this, "Select");
	selectionManager.selectMesh(meshID);
	renderer.UpdateSelection(selectionManager);
	updateGizmos();
	update();
}



// Moves the selected element button back one - accessed by the controller
void Viewport::cyclePrev() {
	for (int i = 0; i < std::size(elementButtons); i++) {
		if (elementButtons[i]->isChecked()) {
			// Swings around to the end of the array if the first button is selected
			if (i == 0 && elementButtons[std::size(elementButtons) - 1]->isEnabled()) {
				elementButtons[i]->setChecked(false);
				elementButtons[std::size(elementButtons) - 1]->setChecked(true);
				setElementByIndex(std::size(elementButtons) - 1);
				update();
				updateGizmos();
			}
			// Selects the previous button otherwise (as long as it's enabled)
			else if(elementButtons[i - 1]->isEnabled()) {
				elementButtons[i]->setChecked(false);
				elementButtons[i - 1]->setChecked(true);
				setElementByIndex(i - 1);
				update();
				updateGizmos();
			}
			return;
		}
	}
}

// Moves the selected element button forward one - accessed by the controller
void Viewport::cycleNext() {
	for (int i = 0; i < std::size(elementButtons); i++) {
		if (elementButtons[i]->isChecked()) {
			// Swings around to the first button if the last button is selected
			if (i == std::size(elementButtons) - 1 && elementButtons[0]->isEnabled()) {
				elementButtons[i]->setChecked(false);
				elementButtons[0]->setChecked(true);
				setElementByIndex(0);
				update();
				updateGizmos();
			}
			// Selects the next button otherwise
			else if(i < std::size(elementButtons) && elementButtons[i + 1]->isEnabled()) {
				elementButtons[i]->setChecked(false);
				elementButtons[i + 1]->setChecked(true);
				setElementByIndex(i + 1);
				update();
				updateGizmos();
			}
			return;
		}
	}
}

SelectionItem Viewport::createSelectionItem(const Vec2u& ids)
{
	if (ids.y == MAX_UINT) { return { MAX_UINT, MAX_UINT }; }
	if (selectionManager.getActiveElement() == OBJECT) {
		return{ ids.x, ids.x };
	}
	
	return { ids.x, ids.y };
}

// ---------------------------------------------------------------------------------------------
// Drag Actions & Helpers ----------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

bool Viewport::translateFreeDrag() {
	if (selectionManager.getSelectedItems().empty()) { return false; }

	Vec3f f, u, r;
	// AI-generated code: Uses the active simple-mode quadrant's camera basis.
	renderer.GetActiveViewDirections(f, u, r);

	const float SCALE = 0.01f;
	const Vec2f& uv = mouseAction.mouseDragChange;
	Vec3f translation = -SCALE * (uv.x * r + uv.y * u);

	bool transformed = false;

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage()) {
			ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			if (image && !image->locked) {
				image->position += translation;
				transformed = true;
			}
			continue;
		}
		if (item.meshId >= scene.MeshCount()) {
			continue;
		}

		// Translate depending on which element type.
		HalfEdgeMesh* mesh = scene[item.meshId];
		switch (selectionManager.getActiveElement()) {
		case OBJECT:
			mesh->TranslatePos(translation);
			break;
		case VERTEX:
			mesh->TranslateVertex(item.componentId, mesh->WorldDirToLocalDir(translation));
			break;
		case EDGE:
			mesh->TranslateEdge(item.componentId, mesh->WorldDirToLocalDir(translation));
			break;
		case FACE:
			mesh->TranslateFace(item.componentId, mesh->WorldDirToLocalDir(translation));
			break;
		}

		transformed = true;
	}

	if (transformed) {
		if (selectionManager.getActiveElement() == OBJECT) {
			renderer.UpdateTransforms();
		}
		else {
			renderer.UpdateGeometry();
		}
	}

	return transformed;
}

void Viewport::initActionDirsToSelectedNormals() {
	// Get all selected items.
	const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();

	bool noValidItems = true;
	actionParams.dirs.assign(selectedItems.size(), Vec3f(0.0f));

	// For each selected item, get normal direction
	for (size_t i = 0; i < selectedItems.size(); ++i) {
		const SelectionItem& item = selectedItems[i];
		if (item.meshId >= scene.MeshCount()) {
			continue;
		}

		switch (selectionManager.getActiveElement()) {
		case VERTEX:
			actionParams.dirs[i] = scene[item.meshId]->GetVertexNormal(item.componentId);
			break;
		case EDGE:
			actionParams.dirs[i] = scene[item.meshId]->GetEdgeNormal(item.componentId);
			break;
		case FACE:
			actionParams.dirs[i] = scene[item.meshId]->GetFaceNormal(item.componentId);
			break;
		}

		noValidItems = false;
	}

	if (noValidItems) { actionParams.ClearActionDirs(); }
}

void Viewport::initActionDirsToElementNormals(Element elementType, uint mesh) {
	actionParams.dirs.clear();
	actionParams.dirs.reserve(actionParams.elements.size());
	actionParams.elementType = elementType;
	actionParams.mesh = mesh;

	// For each selected item, get normal direction
	for (uint element : actionParams.elements) {
		switch (elementType) {
		case VERTEX:
			actionParams.dirs.push_back(scene[mesh]->GetVertexNormal(element));
			break;
		case EDGE:
			actionParams.dirs.push_back(scene[mesh]->GetEdgeNormal(element));
			break;
		case FACE:
			actionParams.dirs.push_back(scene[mesh]->GetFaceNormal(element));
			break;
		}
	}
}

void Viewport::translateSelections() {
	// Compute translation's scale factor
	const float SCALE_COEF = 0.01f;
	float scale = SCALE_COEF * mouseAction.mouseDragChange.Dot(mouseAction.initialDragDir);

	// Translate selected elements
	const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();
	for (size_t i = 0; i < actionParams.dirs.size(); ++i) {
		const SelectionItem& item = selectedItems[i];
		if (item.meshId >= scene.MeshCount()) {
			continue;
		}

		switch (selectionManager.getActiveElement()) {
		case VERTEX:
			scene[item.meshId]->TranslateVertex(item.componentId, actionParams.dirs[i] * scale);
			break;
		case EDGE:
			scene[item.meshId]->TranslateEdge(item.componentId, actionParams.dirs[i] * scale);
			break;
		case FACE:
			scene[item.meshId]->TranslateFace(item.componentId, actionParams.dirs[i] * scale);
			break;
		}
	}
}

void Viewport::translateActionElements() {
	// Compute translation's scale factor
	const float SCALE_COEF = 0.01f;
	float scale = SCALE_COEF * mouseAction.mouseDragChange.Dot(mouseAction.initialDragDir);

	for (uint i = 0; i < actionParams.elements.size(); ++i) {
		switch (actionParams.elementType) {
		case VERTEX:
			scene[actionParams.mesh]->TranslateVertex(actionParams.elements[i], actionParams.dirs[i] * scale);
			break;
		case EDGE:
			scene[actionParams.mesh]->TranslateEdge(actionParams.elements[i], actionParams.dirs[i] * scale);
			break;
		case FACE:
			scene[actionParams.mesh]->TranslateFace(actionParams.elements[i], actionParams.dirs[i] * scale);
			break;
		}
	}
}

bool Viewport::translateOutDrag() {
	// If there are no selected elements, do nothing.
	if (selectionManager.getSelectedItems().empty()) { return false; }

	// If we are selecting objects, translate free instead of out.
	if (selectionManager.getActiveElement() == OBJECT) {
		return translateFreeDrag();
	}

	// If this is the first drag step, compute normal directions
	if (mouseAction.firstMoveEvent) {
		initActionDirsToSelectedNormals();
	}

	if (actionParams.dirs.empty()) { return false; }

	// Get all selected items.
	const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();

	// Translate
	translateSelections();

	renderer.UpdateGeometry();

	return true;
}

// AI-generated Code
bool Viewport::translateEdgeDrag() {
	// Edge translation is defined for vertices: the vertex remains selected and
	// moves along one of its incident edges.  The edge is selected from the
	// direction of the first drag movement.
	if (selectionManager.getActiveElement() != VERTEX ||
		selectionManager.getSelectedItems().size() != 1) {
		return false;
	}

	const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();

	if (mouseAction.firstMoveEvent) {
		Vec3f forward, up, right;
		// AI-generated code: Uses the active simple-mode quadrant's camera basis.
		renderer.GetActiveViewDirections(forward, up, right);

		// Mouse positions are converted to a bottom-left origin in the Qt event
		// handlers. Camera::directions() uses the opposite-handed basis from the
		// view matrix (its right/up vectors point toward screen-left/down), so
		// negate both axes before comparing projected edges to the mouse vector.
		const Vec2f& dragDir = mouseAction.initialDragDir;
		if (dragDir.LengthSquared() < 1e-12f) {
			return false;
		}

		edgeDragEdges.clear();
		edgeDragDistances.clear();
		for (const SelectionItem& item : selectedItems) {
			if (item.meshId >= scene.MeshCount()) {
				continue;
			}

			HalfEdgeMesh* mesh = scene[item.meshId];
			const uint edge = mesh->PickOutgoingHalfEdge(
				item.componentId, dragDir, -right, -up);
			if (edge != MAX_UINT) {
				edgeDragEdges.emplace(item, edge);
				edgeDragDistances.emplace(item, 0.0f);
			}
		}
	}

	if (edgeDragEdges.empty()) {
		return false;
	}

	const float delta = 0.01f * mouseAction.mouseDragChange.Dot(mouseAction.initialDragDir);
	bool transformed = false;
	for (const SelectionItem& item : selectedItems) {
		auto edge = edgeDragEdges.find(item);
		auto distance = edgeDragDistances.find(item);
		if (edge == edgeDragEdges.end() || distance == edgeDragDistances.end() ||
			item.meshId >= scene.MeshCount()) {
			continue;
		}

		// Do not allow a reversed drag to carry the vertex past its starting
		// position. Keep reporting the drag as handled at the limit so the
		// camera does not start orbiting when the clamp is reached.
		const float nextDistance = std::max(0.0f, distance->second + delta);
		const float appliedDistance = nextDistance - distance->second;
		distance->second = nextDistance;
		if (std::abs(appliedDistance) > 1e-12f) {
			scene[item.meshId]->TranslateVertexAlongEdge(
				item.componentId, edge->second, appliedDistance);
		}
		transformed = true;
	}

	if (transformed) {
		renderer.UpdateGeometry();
	}

	return transformed;
}

void Viewport::setupBevelDrag() {
	delete beveler;
	beveler = nullptr;

	uint meshId = MAX_UINT;
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (!item.isReferenceImage() && item.meshId < scene.MeshCount()) {
			meshId = item.meshId;
			break;
		}
	}
	if (meshId == MAX_UINT) { return; }

	actionParams.mesh = meshId;
	beveler = new HalfEdgeMeshBeveler(*scene[meshId]);

	Element element = selectionManager.getActiveElement();
	if (element == OBJECT) {
		beveler->StartObjectBevel();
		return;
	}

	std::vector<uint> elements;
	elements.reserve(selectionManager.getSelectedItems().size());

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.meshId != meshId) { continue; }
		elements.push_back(item.componentId);
	}

	switch (element) {
	case EDGE:
		beveler->StartEdgeBevel(elements);
		break;
	case FACE:
		beveler->StartFaceBevel(elements);
		break;
	case VERTEX:
		beveler->StartVertexBevel(elements);
		break;
	}

	renderer.UpdateSelection(selectionManager);

	return;
}

bool Viewport::bevelDrag() {
	if (selectionManager.getSelectedItems().empty()) { return false; }

	if (mouseAction.firstMoveEvent) {
		setupBevelDrag();
	}

	if (!beveler) { return false; }

	float factor = (mouseAction.mouseDragPosUV - mouseAction.mouseDragStartPosUV).Length();
	factor = std::min(factor, 0.25f) / 0.25f;

	beveler->AdjustBevel(factor);

	renderer.UpdateGeometry();

	return true;
}

bool Viewport::roofExtrudeDrag() {
#ifdef CGAL_AVAILABLE
	Element activeElm = selectionManager.getActiveElement();
	if (activeElm != FACE || selectionManager.getSelectedItems().empty()) { return false; }

	if (actionParams.stage == 0) {
		actionParams.ClearActionDirs();
		actionParams.ClearElements();

		// Moved this over from mousePress
		for (const SelectionItem& item : selectionManager.getSelectedItems()) {
			if (item.meshId >= scene.MeshCount()) {
				continue;
			}
			actionParams.dirs.emplace_back();
			actionParams.elements.push_back(MAX_UINT);
			actionParams.elements.push_back(item.meshId);
			scene[item.meshId]->RoofExtrude(item.componentId, actionParams.elements,
				actionParams.dirs.back());
		}

		if (actionParams.elements.empty()) { return false; }
		actionParams.stage = 1;
	}

	if (actionParams.elements.empty()) { return false; }

	const uint size = uint(actionParams.elements.size());
	uint currMesh = MAX_UINT;
	int currNorm = -1;

	const float SCALE_COEF = 0.01f;
	float scale = SCALE_COEF * mouseAction.mouseDragChange.Dot(mouseAction.initialDragDir);

	for (uint i = 0; i < size; ++i) {
		if (actionParams.elements[i] == MAX_UINT) {
			++i;
			currMesh = actionParams.elements[i];
			++currNorm;
		}
		else {
			scene[currMesh]->TranslateVertex(actionParams.elements[i], actionParams.dirs[currNorm] * scale);
		}
	}

	makeCurrent();
	renderer.UpdateGeometry();
	update();

	return true;
#else
	return false;
#endif
}

bool Viewport::setupInsetDrag() {
#ifdef CGAL_AVAILABLE
	if (insetter) { delete insetter; insetter = nullptr; }

	uint meshId = selectionManager.getSelectedItems()[0].meshId;
	if (meshId >= scene.MeshCount()) { return false; }

	insetter = new InsetBuilder(*scene[meshId]);

	std::vector<uint> elements;
	elements.reserve(selectionManager.getSelectedItems().size());

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.meshId != meshId) { continue; }
		elements.push_back(item.componentId);
	}

	insetter->StartInset(elements);

	return true;
#else
	return false;
#endif
}

bool Viewport::insetDrag() {
#ifdef CGAL_AVAILABLE
	Element activeElm = selectionManager.getActiveElement();
	// object included in statement temporarily
	if (activeElm != FACE) { return false; }
	if (selectionManager.getSelectedItems().empty()) { return false; }

	if (mouseAction.firstMoveEvent) {
		setupInsetDrag();
	}

	if (!insetter) { return false; }

	float factor = (mouseAction.mouseDragPosUV - mouseAction.mouseDragStartPosUV).Length();
	factor = std::min(factor, 0.25f) / 0.25f;

	insetter->PreviewInset(factor);

	renderer.UpdateGeometry();

	return true;
#else
	return false;
#endif
}

void Viewport::extrudeSelectedElements() {
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.meshId >= scene.MeshCount()) { continue; }

		scene[item.meshId]->Extrude(item.componentId);
	}
}

bool Viewport::extrudeDrag() {
	if (selectionManager.getSelectedItems().empty()) { return false; }

	if (selectionManager.getActiveElement() != FACE) { 
		const bool beveled = bevelDrag();
		if (mouseAction.firstMoveEvent && beveled) {
			actionParams.stage = 1;
		}
		return beveled;
	}

	// Compute normals if this is the first move event
	if (mouseAction.firstMoveEvent) {
		initActionDirsToSelectedNormals();
	}

	if (actionParams.dirs.empty()) { return false; }

	// Extrude selected elements if this is the first move event
	if (mouseAction.firstMoveEvent) {
		extrudeSelectedElements();
		renderer.UpdateSelection(selectionManager);
	}

	// Translated extruded faces
	translateSelections();

	renderer.UpdateGeometry();

	return true;
}

bool Viewport::scaleDrag() {
	if (selectionManager.getSelectedItems().empty()) {
		return false;
	}

	float factor = 0.01f * mouseAction.mouseDragChange.Dot(mouseAction.initialDragDir);
	const Element activeElement = selectionManager.getActiveElement();

	if (activeElement == EDGE || activeElement == FACE) {
		const bool scaled = scaleSelectedComponents(factor, 0, true);
		if (scaled) {
			renderer.UpdateGeometry();
		}
		return scaled;
	}

	if (activeElement == VERTEX) {
		return false;
	}

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage()) {
			ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			if (image && !image->locked) {
				// AI generated for world scaling.
				if (localScale) {
					image->scale += Vec3f(factor);
					image->scale.x = std::max(0.001f, image->scale.x);
					image->scale.y = std::max(0.001f, image->scale.y);
					image->scale.z = std::max(0.001f, image->scale.z);
				}
				else {
					image->ScaleWorld(Vec3f(std::max(0.001f, 1.0f + factor)));
				}
			}
		}
		else if (item.meshId < scene.MeshCount()) {
			// AI generated for world scaling.
			if (localScale) {
				scene[item.meshId]->AddScale(factor);
			}
			else {
				scene[item.meshId]->ScaleWorld(Vec3f(std::max(0.001f, 1.0f + factor)));
			}
		}
	}

	if (localScale) renderer.UpdateTransforms(); // AI modified for world scaling.
	// AI generated for world scaling.
	else renderer.UpdateGeometry();

	return true;
}

bool Viewport::scaleSelectedComponents(float amount, uint axis, bool uniform) {
	const Element activeElement = selectionManager.getActiveElement();
	// If the active element is not edge or face, or there is no selection, do nothing.
	if ((activeElement != EDGE && activeElement != FACE) ||
		selectionManager.getSelectedItems().empty() || (!uniform && axis >= 3)) {
		return false;
	}

	// Collect all relevant vertices, pivots, and the number of pivots.
	std::unordered_map<uint, std::unordered_set<uint>> selectedVertices;
	std::unordered_map<uint, Vec3f> pivotSums;
	std::unordered_map<uint, uint> pivotCounts;

	// Loop through each selected item.
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.meshId >= scene.MeshCount()) {
			continue;
		}

		// Get the mesh, and collect the vertices that are within the selection.
		HalfEdgeMesh* mesh = scene[item.meshId];
		std::unordered_set<uint>& vertices = selectedVertices[item.meshId];
		std::vector<uint> componentVertices;
		// Init pivot sum.
		if (!pivotCounts.count(item.meshId)) {
			pivotSums[item.meshId] = Vec3f(0.0f);
		}

		// Collect edge vertices, calculate pivots.
		if (activeElement == EDGE) {
			componentVertices.reserve(2);
			mesh->GetEdgeVertices(item.componentId, componentVertices);
			pivotSums[item.meshId] += mesh->GetEdgeCenter(item.componentId);
		}
		// Collect face vertices, calculate pivots.
		else {
			mesh->GetFaceVertices(item.componentId, componentVertices);
			pivotSums[item.meshId] += mesh->faceCentroid(item.componentId);
		}
		vertices.insert(componentVertices.begin(), componentVertices.end());
		++pivotCounts[item.meshId];
	}

	if (selectedVertices.empty()) {
		return false;
	}

	// Convert mouse movement into scale multiplier.
	const float multiplier = std::max(0.001f, 1.0f + amount);
	// Get scale factors, if uniform ignore axis.
	Vec3f factors(uniform ? multiplier : 1.0f);
	if (!uniform) {
		factors[axis] = multiplier;
	}

	// AI generated for world scaling.
	bool scaled = false;
	// Scale all the relevant vertices by factor.
	for (auto& [meshId, vertices] : selectedVertices) {
		HalfEdgeMesh* mesh = scene[meshId];
		std::vector<uint> vertexIds(vertices.begin(), vertices.end());
		const Vec3f pivot = pivotSums[meshId] / float(pivotCounts[meshId]);
		// AI generated for world scaling.
		if (localScale || uniform) {
			mesh->ScaleVertices(vertexIds, pivot, factors);
			scaled = true;
		}
		else {
			scaled = mesh->ScaleVerticesWorld(vertexIds, pivot, factors) || scaled;
		}
	}

	return scaled; // AI modified for world scaling.
}

bool Viewport::rotateDrag() {
	if (selectionManager.getActiveElement() != OBJECT || selectionManager.getSelectedItems().empty()) {
		return false;
	}const uint NO_HOVER = 4294967295u;


	Vec3f f, u, r;
	// AI-generated code: Uses the active simple-mode quadrant's camera basis.
	renderer.GetActiveViewDirections(f, u, r);

	Vec3f dir = mouseAction.mouseDragChange.y * r - mouseAction.mouseDragChange.x * u;
	float length = dir.Length();
	if (length == 0.0f) {
		return false;
	}
	dir /= length;

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage()) {
			ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			if (!image || image->locked) { continue; }
			Matrix3f original;
			original.SetRotationZYX(degreesToRadians(image->rotation.x), degreesToRadians(image->rotation.y), degreesToRadians(image->rotation.z));
			Matrix3f delta;
			delta.SetRotation(dir, -length * 0.01f);
			delta *= original;
			image->rotation = matrixToEulerAngle(delta);
			continue;
		}
		if (item.meshId >= scene.MeshCount()) { continue; }

		Vec3f eulerRot = scene[item.meshId]->Rot();
		Matrix3f origRot;
		origRot.SetRotationZYX(degreesToRadians(eulerRot.x), degreesToRadians(eulerRot.y), degreesToRadians(eulerRot.z));

		Matrix3f rot;
		rot.SetRotation(dir, length * 0.01f);
		rot *= origRot;

		scene[item.meshId]->Rot(matrixToEulerAngle(rot));
	}

	renderer.UpdateTransforms();

	return true;
}

bool Viewport::rotateGizmoDrag() {
	// If we aren't dragging the gizmo, or the active element is not object, or there is nothing selected, do nothing.
	if (!draggingGizmo ||
		selectionManager.getActiveElement() != OBJECT ||
		selectionManager.getSelectedItems().empty()) {
		return false;
	}

	// The center cube performs unconstrained rotation.
	if (draggedGizmoAxis == 3) {
		const bool rotated = rotateDrag();
		if (rotated) {
			emitPrimarySelectionRotChanged();
		}
		return rotated;
	}

	if (draggedGizmoAxis >= 3) {
		return false;
	}

	if (draggedRotationAxis.LengthSquared() <= 1e-8f) {
		return false;
	}

	Vec3f forward, up, right;
	// AI-generated code: Uses the active simple-mode quadrant's camera basis.
	renderer.GetActiveViewDirections(forward, up, right);
	Vec3f screenTangent = draggedRotationAxis.Cross(forward);
	if (screenTangent.LengthSquared() <= 1e-8f) {
		screenTangent = draggedRotationAxis.Cross(up);
	}
	if (screenTangent.LengthSquared() <= 1e-8f) {
		return false;
	}
	screenTangent.Normalize();
	const Vec2f tangentScreen(screenTangent.Dot(right), screenTangent.Dot(up));
	// Invert the screen-drag direction so the mesh follows the gizmo handle.
	const float angle = -0.01f * Vec2f(-mouseAction.mouseDragChange.x,
		-mouseAction.mouseDragChange.y).Dot(tangentScreen);
	if (std::abs(angle) <= 1e-8f) {
		return false;
	}

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage()) {
			ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			if (!image || image->locked) { continue; }
			Matrix3f original;
			original.SetRotationZYX(degreesToRadians(image->rotation.x), degreesToRadians(image->rotation.y), degreesToRadians(image->rotation.z));
			Matrix3f delta;
			delta.SetRotation(draggedRotationAxis, -angle);
			delta *= original;
			image->rotation = matrixToEulerAngle(delta);
			continue;
		}
		if (item.meshId >= scene.MeshCount()) continue;
		const Vec3f euler = scene[item.meshId]->Rot();
		Matrix3f original;
		original.SetRotationZYX(degreesToRadians(euler.x), degreesToRadians(euler.y), degreesToRadians(euler.z));
		Matrix3f delta;
		delta.SetRotation(draggedRotationAxis, angle);
		delta *= original;
		scene[item.meshId]->Rot(matrixToEulerAngle(delta));
	}
	renderer.UpdateTransforms();
	emitPrimarySelectionRotChanged();
	return true;
}

// ----------------------------------------------------------------------------------------------------
// Gizmos ---------------------------------------------------------------------------------------------
// ----------------------------------------------------------------------------------------------------

// Constrain the drag to the world-space axis captured on mouse press.
bool Viewport::translateGizmoDrag() {
	if (!draggingGizmo ||
		selectionManager.getSelectedItems().empty()) {
		return false;
	}

	// The center cube is free, it should translate free.
	if (draggedGizmoAxis == 3) {
		const bool transformed = translateFreeDrag();
		if (transformed) {
			emitPrimarySelectionPosChanged();
		}
		return transformed;
	}

	// Invalid axis don't do anything.
	if (draggedGizmoAxis >= 3) {
		return false;
	}

	Vec3f forward, up, right;
	// AI-generated code: Uses the active simple-mode quadrant's camera basis.
	renderer.GetActiveViewDirections(forward, up, right);

	Vec3f axis;
	switch (draggedGizmoAxis) {
	case 0: axis = Vec3f(1.0f, 0.0f, 0.0f); break;
	case 1: axis = Vec3f(0.0f, 1.0f, 0.0f); break;
	case 2: axis = Vec3f(0.0f, 0.0f, 1.0f); break;
	default: return false;
	}

	// Translation gizmos use world-space axes rather than the selected object's
	// local orientation.
	axis.Normalize();

	// Project the selected world axis onto the screen to determine how much
	// the mouse moved along it. An axis aimed directly at the camera has no
	// stable screen direction.
	Vec2f axisScreen(axis.Dot(right), axis.Dot(up));
	const float axisScreenLength = axisScreen.Length();
	if (axisScreenLength < 1e-6f) {
		return false;
	}
	axisScreen /= axisScreenLength;

	Vec2f change;
	change.x = -mouseAction.mouseDragChange.x;
	// Qt coordinates were converted to bottom-left origin in the mouse
	// handlers, so invert the vertical delta to match the FLTK drag math.
	change.y = -mouseAction.mouseDragChange.y;
	const Vec3f worldTranslation = axis * (0.01f * change.Dot(axisScreen));

	bool transformed = false;
	std::unordered_set<uint64_t> transformedObjects;
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage()) {
			ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			const uint64_t key = packUints(static_cast<uint>(SelectionTargetType::ReferenceImage), item.componentId);
			if (image && !image->locked && transformedObjects.insert(key).second) {
				image->position += worldTranslation;
				transformed = true;
			}
			continue;
		}
		if (item.meshId >= scene.MeshCount()) {
			continue;
		}

		HalfEdgeMesh* mesh = scene[item.meshId];
		switch (selectionManager.getActiveElement()) {
		case OBJECT:
			if (transformedObjects.insert(packUints(static_cast<uint>(SelectionTargetType::Mesh), item.meshId)).second) {
				mesh->TranslatePos(worldTranslation);
				transformed = true;
			}
			break;
		case VERTEX:
			mesh->TranslateVertex(item.componentId,
				mesh->WorldDirToLocalDir(worldTranslation));
			transformed = true;
			break;
		case EDGE:
			mesh->TranslateEdge(item.componentId,
				mesh->WorldDirToLocalDir(worldTranslation));
			transformed = true;
			break;
		case FACE:
			mesh->TranslateFace(item.componentId,
				mesh->WorldDirToLocalDir(worldTranslation));
			transformed = true;
			break;
		}
	}

	if (transformed) {
		if (selectionManager.getActiveElement() == OBJECT) renderer.UpdateTransforms();
		else renderer.UpdateGeometry();
		emitPrimarySelectionPosChanged();
	}
	return transformed;
}

bool Viewport::scaleGizmoDrag() {
	// Do nothing if we aren't dragging a gizmo, if vertices are the active element, or have no selection.
	if (!draggingGizmo ||
		selectionManager.getActiveElement() == VERTEX ||
		selectionManager.getSelectedItems().empty()) {
		return false;
	}

	// The center cube should uniform scale.
	if (draggedGizmoAxis == 3) {
		const bool scaled = scaleDrag();
		if (scaled) {
			emitPrimarySelectionScaleChanged();
		}
		return scaled;
	}

	if (draggedGizmoAxis >= 3) {
		return false;
	}

	Vec3f forward, up, right;
	// AI-generated code: Uses the active simple-mode quadrant's camera basis.
	renderer.GetActiveViewDirections(forward, up, right);

	Vec3f axis;
	switch (draggedGizmoAxis) {
	case 0: axis = Vec3f(1.0f, 0.0f, 0.0f); break;
	case 1: axis = Vec3f(0.0f, 1.0f, 0.0f); break;
	case 2: axis = Vec3f(0.0f, 0.0f, 1.0f); break;
	default: return false;
	}
	// AI-generated: Match scale-axis dragging to the rotated gizmo display.
	// Don't scale by local space axes unless specified.
	if (localScale) axis = getGizmoRotation() * axis;
	axis.Normalize();

	// Project the selected world axis onto the screen to determine how much
	// the mouse moved along it. An axis aimed directly at the camera has no
	// stable screen direction.
	Vec2f axisScreen(axis.Dot(right), axis.Dot(up));
	const float axisScreenLength = axisScreen.Length();
	if (axisScreenLength < 1e-6f) {
		return false;
	}
	axisScreen /= axisScreenLength;

	// Qt coordinates were converted to bottom-left origin in the mouse
	// handlers, so invert the vertical delta to match the FLTK drag math.
	Vec2f change(-mouseAction.mouseDragChange.x, -mouseAction.mouseDragChange.y);
	const float factor = 0.01f * change.Dot(axisScreen);

	bool scaled = false;
	const Element activeElement = selectionManager.getActiveElement();
	// If we are scaling edges or faces
	if (activeElement == EDGE || activeElement == FACE) {
		scaled = scaleSelectedComponents(factor, draggedGizmoAxis, false); // AI modified for world scaling.
	}
	// Else we are scaling meshes.
	else {
		for (const SelectionItem& item : selectionManager.getSelectedItems()) {
			if (item.isReferenceImage()) {
				ReferenceImage* image = scene.FindReferenceImage(item.componentId);
				if (image && !image->locked && draggedGizmoAxis < 3) {
					// AI generated for world scaling.
					if (localScale) {
						const float newScale = std::max(0.001f, image->scale[draggedGizmoAxis] + factor);
						image->scale[draggedGizmoAxis] = newScale;
					}
					else {
						Vec3f factors(1.0f);
						factors[draggedGizmoAxis] = std::max(0.001f, 1.0f + factor);
						image->ScaleWorld(factors);
					}
					scaled = true;
				}
				continue;
			}
			if (item.meshId < scene.MeshCount()) {
				HalfEdgeMesh* mesh = scene[item.meshId];
				// AI generated for world scaling.
				if (localScale) {
					const float newScale = std::max(0.001f, mesh->Scale()[draggedGizmoAxis] + factor);
					mesh->Scale(static_cast<int>(draggedGizmoAxis), newScale);
				}
				else {
					Vec3f factors(1.0f);
					factors[draggedGizmoAxis] = std::max(0.001f, 1.0f + factor);
					mesh->ScaleWorld(factors);
				}
				scaled = true;
			}
		}
	}

	if (scaled) {
		if (activeElement == OBJECT && localScale) renderer.UpdateTransforms(); // AI modified for world scaling.
		else renderer.UpdateGeometry();
		emitPrimarySelectionScaleChanged();
	}
	return scaled;
}

// AI-generated: Builds the gizmo orientation from the first selected mesh.
Matrix3f Viewport::getGizmoRotation() const {
	Matrix3f rotation;
	rotation.SetIdentity();

	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage()) {
			const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
			if (!image) { continue; }
			rotation = image->RotationMatrix(); // AI modified for world scaling.
			break;
		}
		if (item.meshId >= scene.MeshCount()) {
			continue;
		}

		const Vec3f& eulerRotation = scene[item.meshId]->Rot();
		rotation.SetRotationZYX(
			degreesToRadians(eulerRotation.x),
			degreesToRadians(eulerRotation.y),
			degreesToRadians(eulerRotation.z));
		break;
	}

	return rotation;
}

// AI-generated code
void Viewport::updateGizmos() {
	Matrix3f gizmoRotation = getGizmoRotation();

	// Update translation gizmo.
	if (actionParams.action == TRANSLATE_AXIS) {
		const bool translationAction = actionParams.action == TRANSLATE_AXIS;
		const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();

		// If nothing selected, clear gizmos.
		if (!translationAction || selectedItems.empty()) {
			renderer.ClearGizmos();
			return;
		}

		// Get the average position of all selected elements.

		Vec3f positionSum(0.0f);
		uint positionCount = 0;

		for (const SelectionItem& item : selectedItems) {
			if (item.isReferenceImage()) {
				const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
				if (image) {
					positionSum += image->position;
					++positionCount;
				}
				continue;
			}
			if (item.meshId >= scene.MeshCount()) {
				continue;
			}

			HalfEdgeMesh* mesh = scene[item.meshId];
			Vec3f worldPosition = mesh->Pos();

			switch (selectionManager.getActiveElement()) {
			case OBJECT:
				// An object is positioned at its local origin.
				break;
			case VERTEX:
				worldPosition += mesh->getTransform3x3() * mesh->GetVertexPosition(item.componentId);
				break;
			case EDGE:
				worldPosition += mesh->getTransform3x3() * mesh->GetEdgeCenter(item.componentId);
				break;
			case FACE:
				worldPosition += mesh->getTransform3x3() * mesh->faceCentroid(item.componentId);
				break;
			}

			positionSum += worldPosition;
			++positionCount;
		}

		// If no positions, clear gizmos.
		if (positionCount == 0) {
			renderer.ClearGizmos();
			return;
		}

		// When translating we want to use the world space rotation, not local.
		gizmoRotation.SetIdentity();

		// Give averaged position and the current highlighted axis to the renderer.
		const uint highlightedAxis = draggingGizmo ? draggedGizmoAxis : hoveredGizmoAxis;
		renderer.UpdateGizmos(positionSum / float(positionCount), highlightedAxis,
			GizmoRenderer::Type::Translation, gizmoRotation);
	}
	// Update scale gizmo.
	else if (actionParams.action == SCALE) {
		const bool scaleAction = actionParams.action == SCALE;
		const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();

		// A single vertex has no extent to scale, so only that element mode omits
		// the scale gizmo.
		const Element activeElement = selectionManager.getActiveElement();
		if (!scaleAction || activeElement == VERTEX || // AI modified for world scaling.
			selectedItems.empty()) {
			renderer.ClearGizmos();
			return;
		}

		// Use the average selected-element center as the shared scale pivot.

		Vec3f positionSum(0.0f);
		uint positionCount = 0;

		for (const SelectionItem& item : selectedItems) {
			if (item.isReferenceImage()) {
				const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
				if (image) {
					positionSum += image->position;
					++positionCount;
				}
				continue;
			}
			if (item.meshId >= scene.MeshCount()) {
				continue;
			}

			HalfEdgeMesh* mesh = scene[item.meshId];
			Vec3f worldPosition = mesh->Pos();

			switch (selectionManager.getActiveElement()) {
			case OBJECT:
				break;
			case EDGE:
				worldPosition = mesh->LocalPosToWorldPos(mesh->GetEdgeCenter(item.componentId));
				break;
			case FACE:
				worldPosition = mesh->LocalPosToWorldPos(mesh->faceCentroid(item.componentId));
				break;
			default:
				continue;
			}

			positionSum += worldPosition;
			++positionCount;
		}

		// If no positions, clear gizmos.
		if (positionCount == 0) {
			renderer.ClearGizmos();
			return;
		}

		// When scaling we want to use the world space rotation, not local.
		if (!localScale) gizmoRotation.SetIdentity();

		// Give averaged position and the current highlighted axis to the renderer.
		const uint highlightedAxis = draggingGizmo ? draggedGizmoAxis : hoveredGizmoAxis;
		renderer.UpdateGizmos(positionSum / float(positionCount), highlightedAxis,
			GizmoRenderer::Type::Scale, gizmoRotation);
	}
	// Update rotate gizmo.
	else if (actionParams.action == ROTATE) {
		const bool rotateAction = actionParams.action == ROTATE;
		const std::vector<SelectionItem>& selectedItems = selectionManager.getSelectedItems();

		// If nothing selected, or the active element is not objects, clear gizmos.
		if (!rotateAction || selectionManager.getActiveElement() != OBJECT ||
			selectedItems.empty()) {
			renderer.ClearGizmos();
			return;
		}

		// Get the average position of all selected elements, only objects as rotate is only defined for objects.

		Vec3f positionSum(0.0f);
		uint positionCount = 0;

		for (const SelectionItem& item : selectedItems) {
			if (item.isReferenceImage()) {
				const ReferenceImage* image = scene.FindReferenceImage(item.componentId);
				if (image) {
					positionSum += image->position;
					++positionCount;
				}
				continue;
			}
			if (item.meshId >= scene.MeshCount()) {
				continue;
			}

			HalfEdgeMesh* mesh = scene[item.meshId];
			Vec3f worldPosition = mesh->Pos();

			positionSum += worldPosition;
			++positionCount;
		}

		// If no positions, clear gizmos.
		if (positionCount == 0) {
			renderer.ClearGizmos();
			return;
		}

		// Give averaged position and the current highlighted axis to the renderer.
		const uint highlightedAxis = draggingGizmo ? draggedGizmoAxis : hoveredGizmoAxis;
		renderer.UpdateGizmos(positionSum / float(positionCount), highlightedAxis,
			GizmoRenderer::Type::Rotation, gizmoRotation);
	}
	// Else, undefined gizmo, clear all gizmos.
	else {
		renderer.ClearGizmos();
	}
}

// -------------------------------------------------------------------------------------------------
// Hover Visuals -----------------------------------------------------------------------------------
// -------------------------------------------------------------------------------------------------

// AI Generated Code
bool Viewport::updateHoverVisual(const Vec2f& pos) {
	const Vec2u displayPixel = displayPixelFromLogical(pos);
	const Vec2u pixel = physicalPixelFromLogical(pos);
	const uint x = pixel.x;
	const uint y = pixel.y;

	const Vec3u gizmoIds = renderer.GizmoSelectionIds(x, y);
	const bool activeGizmo =
		(actionParams.action == TRANSLATE_AXIS && (gizmoIds.y == 0 || gizmoIds.y == 4)) ||
		(actionParams.action == SCALE && (gizmoIds.y == 1 || gizmoIds.y == 4)) ||
		(actionParams.action == ROTATE && (gizmoIds.y == 2 || gizmoIds.y == 4));
	const bool translationAxisAllowed = !simpleMode || actionParams.action != TRANSLATE_AXIS ||
		simpleModeRenderer.AllowsTranslationAxis(displayPixel, gizmoIds.z);
	const uint newHoveredAxis = translationAxisAllowed &&
		gizmoIds.x == GIZMO_IDENTIFIER && activeGizmo &&
		((gizmoIds.y == 4 && gizmoIds.z == 3) || gizmoIds.z < 3)
		? gizmoIds.z : MAX_UINT;
	const bool gizmoChanged = newHoveredAxis != hoveredGizmoAxis;
	hoveredGizmoAxis = newHoveredAxis;
	if (gizmoChanged) { updateGizmos(); }

	const bool gizmoHit = translationAxisAllowed &&
		gizmoIds.x == GIZMO_IDENTIFIER && activeGizmo &&
		((gizmoIds.y == 4 && gizmoIds.z == 3) || gizmoIds.z < 3);
	const Vec2u selectionIds = gizmoHit
		? Vec2u(MAX_UINT)
		: renderer.SelectionIds(selectionManager.getActiveElement(), x, y);
	const Vec2u oldHover(hoveredSelectionIds.x, hoveredSelectionIds.y);
	const bool meshChanged = selectionIds.x != oldHover.x || selectionIds.y != oldHover.y;
	hoveredSelectionIds = Vec3u(selectionIds.x, selectionIds.y, 0);
	if (meshChanged) {
		if (selectionIds.x == MAX_UINT || selectionIds.y == MAX_UINT) {
			renderer.ClearHover();
		}
		else {
			renderer.UpdateHover(selectionIds.x, selectionIds.y);
		}
	}
	return gizmoChanged || meshChanged;
}
// ---------------------------------------------------------------------------------------------
// Knife ---------------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

Vec2f Viewport::knifeToNdc(const QPointF& pos) const {
	return Vec2f(
		2.0f * static_cast<float>(pos.x()) / std::max(1, width()) - 1.0f,
		1.0f - 2.0f * static_cast<float>(pos.y()) / std::max(1, height()));
}

void Viewport::knifeBegin() {
	knifeSession = true;
	knifePath.clear();
	knifeHasCursor = false;
	knifeOriginals.clear();
	knifeOccluders = KnifeOccluders();
	knifeUnselected = KnifeScreenCover();
	knifeSegmentBlocked.clear();

	// Only selected meshes are cut, but any mesh can hide them
	std::unordered_set<uint> selected;
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.meshId < scene.MeshCount() && selected.insert(item.meshId).second) {
			knifeOriginals.emplace_back(item.meshId, *scene[item.meshId]);
		}
	}
	for (uint i = 0; i < scene.MeshCount(); ++i) {
		knifeOccluders.Add(*scene[i]);
		if (!selected.count(i)) { knifeUnselected.Add(*scene[i]); }
	}
}

void Viewport::knifeRestoreOriginals() {
	for (auto& original : knifeOriginals) {
		if (original.first < scene.MeshCount()) { *scene[original.first] = original.second; }
	}
}

void Viewport::knifeRecompute() {
	if (!knifeSession || !renderer.Initialized()) { return; }

	knifeRestoreOriginals();

	std::vector<Vec2f> path = knifePath;
	if (knifeHasCursor) { path.push_back(knifeCursor); }

	knifeSegmentBlocked.clear();
	if (path.size() >= 2) {
		KnifeCamera camera;
		camera.viewProj = renderer.ViewProjection();
		camera.position = renderer.GetCamera()->position();

		std::vector<char> segmentCut(path.size() - 1, 0);
		for (auto& original : knifeOriginals) {
			if (original.first >= scene.MeshCount()) { continue; }
			// Cut() leaves the mesh untouched when nothing was hit or the result was not valid
			HalfEdgeMeshKnife knife(*scene[original.first]);
			knife.Cut(camera, path, knifeCutThrough, knifeOccluders, &segmentCut);
		}

		// With nothing selected nothing can be cut, so the whole path is gray. Otherwise a segment that cuts
		// nothing but lies over an unselected mesh is most likely meant for that mesh.
		knifeSegmentBlocked.assign(path.size() - 1, knifeOriginals.empty() ? 1 : 0);
		if (!knifeOriginals.empty() && !knifeUnselected.Empty()) {
			knifeUnselected.Project(camera.viewProj);
			for (size_t i = 0; i + 1 < path.size(); ++i) {
				knifeSegmentBlocked[i] = !segmentCut[i] && knifeUnselected.Crosses(path[i], path[i + 1]);
			}
		}
	}

	// The cut (or the restore) changes topology and element ids
	renderer.UpdateGeometry();
	renderer.UpdateSelection(selectionManager);
}

void Viewport::knifeFinish() {
	// Leaving the tool throws away anything unconfirmed
	knifeHasCursor = false;
	knifeRestoreOriginals();
	knifeSession = false;
	knifePath.clear();
	knifeOriginals.clear();
	knifeOccluders = KnifeOccluders();
	knifeUnselected = KnifeScreenCover();
	knifeSegmentBlocked.clear();

	if (renderer.Initialized()) {
		renderer.UpdateGeometry();
		renderer.UpdateSelection(selectionManager);
		updateGizmos();
	}
}

void Viewport::knifeConfirm() {
	if (!knifeSession || knifePath.size() < 2) { return; }

	// The cursor is only a preview. Only clicked points are kept.
	knifeHasCursor = false;
	knifeRecompute();

	// Enter is the commit point. The meshes as they were before the cut are already copied.
	{
		StepScope step(this, "Knife Cut");
		if (recording()) {
			for (auto& original : knifeOriginals) {
				if (original.first < scene.MeshCount()) {
					pendingStep.touchMesh(docRefs, original.first, std::move(original.second));
				}
			}
		}
	}

	// Same tool, next cut starts from the result
	knifeBegin();

	renderer.UpdateSelection(selectionManager);
	updateGizmos();
	update();
}

bool Viewport::knifeCancel() {
	if (!knifeSession || knifePath.empty()) { return false; }

	knifePath.clear();
	knifeRecompute();
	update();
	return true;
}

void Viewport::toggleKnifeCutThrough() {
	knifeCutThrough = !knifeCutThrough;
	knifeRecompute();
	update();
}

void Viewport::drawKnifeOverlay(QPainter& painter) {
	auto toWidget = [this](const Vec2f& ndc) {
		return QPointF((ndc.x * 0.5f + 0.5f) * width(), (1.0f - (ndc.y * 0.5f + 0.5f)) * height());
	};

	// Yellow cuts. Gray cuts nothing: no mesh is selected, or it is over a mesh that isn't.
	const QColor cutColor(255, 220, 60);
	const QColor blockedColor(150, 150, 150);
	auto blocked = [this](size_t segment) {
		return segment < knifeSegmentBlocked.size() && knifeSegmentBlocked[segment];
	};
	bool anyBlocked = false;

	for (size_t i = 0; i + 1 < knifePath.size(); ++i) {
		anyBlocked |= blocked(i);
		painter.setPen(QPen(blocked(i) ? blockedColor : cutColor, 2.0));
		painter.drawLine(toWidget(knifePath[i]), toWidget(knifePath[i + 1]));
	}

	if (knifeHasCursor && !knifePath.empty()) {
		const size_t cursorSegment = knifePath.size() - 1;
		anyBlocked |= blocked(cursorSegment);
		QColor color = blocked(cursorSegment) ? blockedColor : cutColor;
		color.setAlpha(150);
		painter.setPen(QPen(color, 1.0, Qt::DashLine));
		painter.drawLine(toWidget(knifePath.back()), toWidget(knifeCursor));
	}

	// A point is gray when every segment touching it is
	painter.setPen(Qt::NoPen);
	const size_t segmentCount = knifePath.empty() ? 0 : knifePath.size() - 1 + (knifeHasCursor ? 1 : 0);
	for (size_t i = 0; i < knifePath.size(); ++i) {
		const bool before = i > 0, after = i < segmentCount;
		const bool gray = (before || after) && (!before || blocked(i - 1)) && (!after || blocked(i));
		painter.setBrush(gray ? blockedColor : cutColor);
		painter.drawEllipse(toWidget(knifePath[i]), 4.0, 4.0);
	}

	painter.setPen(QColor(255, 255, 255));
	QString hint = "Knife: click to cut, Enter to confirm, Esc to cancel, X cut through: ";
	hint += knifeCutThrough ? "on" : "off";
	if (knifeOriginals.empty()) { hint += "   (select a mesh to cut)"; }
	painter.drawText(QPointF(12.0, 20.0), hint);

	if (anyBlocked) { drawKnifeNotSelectedHint(painter); }
}

void Viewport::drawKnifeNotSelectedHint(QPainter& painter) {
	// A warning panel along the bottom edge, out of the way of the cut. It brings its own dark backing, so the
	// red title reads on any background color, and red stays clear of the yellow cut line and green selection.
	const QString title = "WARNING: Knife tool can't be used on current mesh as it is NOT selected";
	const QString detail = "Press K to leave the knife tool, click the object to select it, then press K again to cut.";
	const QColor warningColor(255, 85, 85);

	const QFont detailFont = painter.font();
	QFont titleFont = detailFont;
	titleFont.setBold(true);
	if (titleFont.pointSizeF() > 0.0) { titleFont.setPointSizeF(titleFont.pointSizeF() * 1.35); }
	else if (titleFont.pixelSize() > 0) { titleFont.setPixelSize(static_cast<int>(titleFont.pixelSize() * 1.35)); }
	const QFontMetricsF titleMetrics(titleFont);
	const QFontMetricsF detailMetrics(detailFont);

	const qreal pad = 14.0;
	const qreal gap = 6.0;
	const qreal textWidth = std::max(titleMetrics.horizontalAdvance(title), detailMetrics.horizontalAdvance(detail));
	const qreal boxWidth = std::min(textWidth + 2.0 * pad, width() - 24.0);
	const qreal boxHeight = titleMetrics.height() + gap + detailMetrics.height() + 2.0 * pad;
	const QRectF box((width() - boxWidth) * 0.5, height() - boxHeight - 24.0, boxWidth, boxHeight);

	painter.save();
	painter.setRenderHint(QPainter::Antialiasing, true);
	painter.setPen(QPen(warningColor, 2.0));
	painter.setBrush(QColor(15, 15, 15, 230));
	painter.drawRoundedRect(box, 6.0, 6.0);

	const QRectF inner = box.adjusted(pad, pad, -pad, -pad);
	painter.setPen(warningColor);
	painter.setFont(titleFont);
	painter.drawText(QRectF(inner.left(), inner.top(), inner.width(), titleMetrics.height()),
		Qt::AlignHCenter | Qt::AlignVCenter, titleMetrics.elidedText(title, Qt::ElideRight, inner.width()));
	painter.setFont(detailFont);
	painter.setPen(QColor(235, 235, 235));
	painter.drawText(QRectF(inner.left(), inner.top() + titleMetrics.height() + gap, inner.width(), detailMetrics.height()),
		Qt::AlignHCenter | Qt::AlignVCenter, detailMetrics.elidedText(detail, Qt::ElideRight, inner.width()));
	painter.restore();
}

// ---------------------------------------------------------------------------------------------
// Loop Cut ------------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

void Viewport::loopCutClearPreview() {
	loopCutHover = Vec2u(MAX_UINT, MAX_UINT);
	loopCutSegments.clear();
	loopCutPoints.clear();
}

void Viewport::loopCutUpdatePreview(const Vec2u& selectionIds) {
	loopCutClearPreview();
	const uint meshId = selectionIds.x;
	const uint edgeId = selectionIds.y;
	if (meshId >= scene.MeshCount() || edgeId >= scene[meshId]->EdgeCount()) { return; }

	loopCutHover = selectionIds;
	HalfEdgeMesh& mesh = *scene[meshId];
	HalfEdgeMeshLoopCutter cutter(mesh);
	cutter.Preview(edgeId, loopCutCount, loopCutSegments, loopCutPoints);

	// The preview is kept in world space and projected when drawn, so it follows the camera
	for (auto& segment : loopCutSegments) {
		segment.first = mesh.LocalPosToWorldPos(segment.first);
		segment.second = mesh.LocalPosToWorldPos(segment.second);
	}
	for (Vec3f& point : loopCutPoints) { point = mesh.LocalPosToWorldPos(point); }
}

void Viewport::handleLoopCutClick(const Vec2u& selectionIds) {
	const uint meshId = selectionIds.x;
	const uint edgeId = selectionIds.y;
	if (meshId == MAX_UINT || edgeId == MAX_UINT ||
		meshId >= scene.MeshCount() || edgeId >= scene[meshId]->EdgeCount()) {
		return;
	}

	touchMesh(meshId);
	HalfEdgeMeshLoopCutter cutter(*scene[meshId]);
	if (!cutter.Cut(edgeId, loopCutCount)) {
		std::cout << "Loop cut rejected: " << cutter.error << std::endl;
		return;
	}

	labelStep("Loop Cut");
	std::cout << "Loop cut through edge " << edgeId << " on mesh " << meshId
		<< " (" << loopCutCount << " cut" << (loopCutCount == 1 ? "" : "s") << ")" << std::endl;
	loopCutClearPreview();
	selectionManager.clearSelection();
	renderer.UpdateGeometry();
	renderer.UpdateSelection(selectionManager);
	renderer.ClearHover();
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	emitSelectionChanged();
	update();
}

void Viewport::changeLoopCutCount(int delta) {
	const int count = std::clamp(static_cast<int>(loopCutCount) + delta, 1, 64);
	if (static_cast<uint>(count) == loopCutCount) { return; }
	loopCutCount = static_cast<uint>(count);
	if (loopCutHover.x != MAX_UINT) { loopCutUpdatePreview(loopCutHover); }
	update();
}

void Viewport::drawLoopCutOverlay(QPainter& painter) {
	// World -> widget pixels. Points behind the camera or past the far plane are skipped.
	auto project = [this](const Vec3f& world, QPointF& out) {
		const Vec3f ndc = renderer.CanonicalVolumePos(world);
		if (!(ndc.z >= -1.0f && ndc.z <= 1.0f)) { return false; }
		out = QPointF((ndc.x * 0.5f + 0.5f) * width(), (1.0f - (ndc.y * 0.5f + 0.5f)) * height());
		return true;
	};

	const QColor color(255, 220, 60);
	painter.setPen(QPen(color, 2.0));
	for (const auto& segment : loopCutSegments) {
		QPointF a, b;
		if (project(segment.first, a) && project(segment.second, b)) { painter.drawLine(a, b); }
	}

	painter.setPen(Qt::NoPen);
	painter.setBrush(color);
	for (const Vec3f& point : loopCutPoints) {
		QPointF p;
		if (project(point, p)) { painter.drawEllipse(p, 3.0, 3.0); }
	}

	painter.setPen(QColor(255, 255, 255));
	QString hint = "Loop Cut: click an edge to cut, +/- number of cuts: ";
	hint += QString::number(loopCutCount);
	hint += ", Esc to leave";
	painter.drawText(QPointF(12.0, 20.0), hint);
}

// ---------------------------------------------------------------------------------------------
// Undo / Redo ---------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------

void Viewport::beginStep(std::string label) {
	if (stepDepth++ == 0 && !applyingHistory) {
		pendingStep.begin(docRefs, std::move(label));
	}
}

void Viewport::commitStep() {
	if (stepDepth == 0) { return; }
	if (--stepDepth > 0 || !pendingStep.isActive()) { return; }

	std::unique_ptr<Command> cmd = pendingStep.commit(docRefs);
	if (cmd) {
		history.push(std::move(cmd));
		emit historyChanged();
	}
}

void Viewport::discardOpenStep() {
	pendingStep.reset();
	stepDepth = 0;
	mouseStepOpen = false;
}

void Viewport::touchSelectedMeshes(bool fullCopy) {
	if (!recording()) { return; }
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (item.isReferenceImage() || item.meshId >= scene.MeshCount()) { continue; }
		if (fullCopy) { touchMesh(item.meshId); }
		else { touchVertexPositions(item.meshId); }
	}
}

HalfEdgeMesh* Viewport::newMeshRecorded(std::string name) {
	HalfEdgeMesh* mesh = scene.NewMesh(std::move(name));
	if (recording()) {
		pendingStep.recordStructural(std::make_unique<AddMeshCommand>(scene.MeshCount() - 1));
	}
	return mesh;
}

void Viewport::deleteMeshRecorded(uint meshId) {
	if (meshId >= scene.MeshCount()) { return; }
	if (!recording()) {
		scene.DeleteMesh(meshId);
		return;
	}
	// The command keeps the mesh, so nothing is copied and the pointer the step holds stays valid.
	auto detached = scene.DetachMesh(meshId);
	pendingStep.recordStructural(std::make_unique<DeleteMeshCommand>(
		meshId, std::move(detached.first), std::move(detached.second)));
}

const char* Viewport::actionLabel(Action action) {
	switch (action) {
	case TRANSLATE_OUT:
	case TRANSLATE_FREE:
	case TRANSLATE_AXIS:
	case TRANSLATE_EDGE: return "Move";
	case SCALE: return "Scale";
	case ROTATE: return "Rotate";
	case EXTRUDE: return "Extrude";
	case BEVEL: return "Bevel";
	case MERGE: return "Merge Vertices";
	case COLLAPSE: return "Collapse Edge";
	case DISSOLVE: return "Dissolve Edge";
	case LOOPCUT: return "Loop Cut";
	case INSET: return "Inset";
	case ROOF_EXTRUDE: return "Roof Extrude";
	default: return "Select";
	}
}

void Viewport::openMouseStep() {
	if (mouseStepOpen) { return; }
	beginStep(actionLabel(actionParams.action));
	mouseStepOpen = true;

	// Capture what the drag may change before it starts. Object transforms, selection and
	// reference images are always captured; meshes only when this action edits them.
	const bool objects = selectionManager.getActiveElement() == OBJECT;
	switch (actionParams.action) {
	case BEVEL:
	case EXTRUDE:
	case INSET:
	case ROOF_EXTRUDE:
		touchSelectedMeshes(true); // topology changes, even in object mode
		break;
	case TRANSLATE_OUT:
	case TRANSLATE_FREE:
	case TRANSLATE_AXIS:
	case TRANSLATE_EDGE:
		if (!objects) { touchSelectedMeshes(false); } // components only move
		break;
	// AI generated for world scaling.
	case SCALE:
		// World scaling can shear a rotated object, so it edits mesh vertices too.
		if (!objects || !localScale) { touchSelectedMeshes(false); }
		break;
	default:
		break; // click tools capture their mesh right before they change it
	}
}

void Viewport::closeMouseStep() {
	if (!mouseStepOpen) { return; }
	mouseStepOpen = false;
	commitStep();
}

void Viewport::cancelExtrudeStage() {
	makeCurrent();
	if (mouseStepOpen && stepDepth == 1 && pendingStep.isActive()) {
		pendingStep.rollback(docRefs);
	}
	discardOpenStep();
	actionParams.stage = 0;
	actionParams.ClearActionDirs();
	actionParams.ClearElements();
	refreshAfterHistory();
}

void Viewport::clearHistory() {
	history.clear();
	emit historyChanged();
}

void Viewport::stepHistory(bool backwards) {
	// A drag owns the document until it is released.
	if (leftButtonDown) { return; }

	// Undo/redo in the middle of an action cancels the action instead, like Esc.
	if (knifeSession && !knifePath.empty()) {
		knifeCancel();
		return;
	}
	if (actionParams.action == EXTRUDE && actionParams.stage == 1) {
		cancelExtrudeStage();
		return;
	}
	if (stepDepth > 0) { return; }

	makeCurrent();
	applyingHistory = true;
	const bool changed = backwards ? history.undo(docRefs) : history.redo(docRefs);
	if (changed) { refreshAfterHistory(); }
	applyingHistory = false;
	emit historyChanged();
}

void Viewport::sanitizeSelection() {
	// Ids are restored as they were saved; drop any that no longer exist so the renderer and
	// the panels never index past the end of a mesh.
	SelectionState state = selectionManager.getState();
	const size_t before = state.items.size();
	state.items.erase(std::remove_if(state.items.begin(), state.items.end(), [&](const SelectionItem& item) {
		if (item.isReferenceImage()) { return scene.FindReferenceImage(item.componentId) == nullptr; }
		if (item.meshId >= scene.MeshCount()) { return true; }
		const HalfEdgeMesh* mesh = scene[item.meshId];
		switch (state.activeElement) {
		case VERTEX: return item.componentId >= mesh->VertexCount();
		case EDGE: return item.componentId >= mesh->EdgeCount();
		case FACE: return item.componentId >= mesh->FaceCount();
		default: return false;
		}
	}), state.items.end());
	if (state.items.size() != before) { selectionManager.setState(state); }
}

void Viewport::syncReferenceTextures() {
	// A deleted image's texture is released on delete, so an image that undo brings back is
	// uploaded again from its file.
	for (const ReferenceImage& reference : scene.ReferenceImages()) {
		if (reference.isNull() || referenceTextureIndices.count(reference.id)) { continue; }
		QImage image(QString::fromStdString(reference.sourcePath));
		if (image.isNull()) { continue; }
		image = image.convertToFormat(QImage::Format_RGBA8888);
		image.flip();
		makeCurrent();
		referenceTextureIndices[reference.id] = imageRenderer.AddTexture(
			image.constBits(), static_cast<uint>(image.width()),
			static_cast<uint>(image.height()), GL_RGBA);
	}
}

void Viewport::applyDisplaySettings() {
	const DisplaySettings& d = displaySettings;
	if (renderer.Initialized()) {
		makeCurrent();
		renderer.FaceColor<true>(d.faceColor);
		renderer.EdgeColor<true>(d.edgeColor);
		renderer.VertexColor<true>(d.vertexColor);
		renderer.BackgroundColor<true>(d.backgroundColor);
		renderer.SelectColor<true>(d.selectColor);
		renderer.HoverColor<true>(d.hoverColor);
		// These bind a shader program, so they need GL. initializeGL applies them once it's ready.
		renderer.SetEdgeRadius(d.edgeRadius);
		renderer.SetVertexScale(d.vertexScale);
	}
	else {
		renderer.FaceColor<false>(d.faceColor);
		renderer.EdgeColor<false>(d.edgeColor);
		renderer.VertexColor<false>(d.vertexColor);
		renderer.BackgroundColor<false>(d.backgroundColor);
		renderer.SelectColor<false>(d.selectColor);
		renderer.HoverColor<false>(d.hoverColor);
	}
	renderer.SetMeshShader(d.meshShader == 1 ? MeshShader::PIXEL : MeshShader::DEFAULT);
	renderer.ShowSurfaces(d.surfacesVisible);
	renderer.ShowEdges(d.edgesVisible);
	renderer.ShowGrid(d.gridVisible);
	renderer.ShowVertices(d.verticesAlwaysVisible || selectionManager.getActiveElement() == VERTEX);
}

void Viewport::refreshAfterHistory() {
	// Commands only change data. Everything derived from it is rebuilt here.
	sanitizeSelection();

	// Tool state that referred to the old document.
	mergeFirstVertex.reset();
	loopCutClearPreview();
	edgeDragEdges.clear();
	edgeDragDistances.clear();
	hoveredSelectionIds = Vec3u(MAX_UINT, MAX_UINT, MAX_UINT);
	hoveredGizmoAxis = MAX_UINT;
	draggingGizmo = false;
	draggedGizmoAxis = MAX_UINT;
	draggedRotationAxis = Vec3f(0.0f);

	syncReferenceTextures();
	applyDisplaySettings();

	// Element mode may have changed with the selection.
	const Element element = selectionManager.getActiveElement();
	const int button = element == VERTEX ? 0 : element == EDGE ? 1 : element == FACE ? 2 : 3;
	elementButtons[button]->setChecked(true);

	bool toolFits = true;
	switch (actionParams.action) {
	case MERGE:
	case TRANSLATE_EDGE: toolFits = element == VERTEX; break;
	case COLLAPSE:
	case DISSOLVE:
	case LOOPCUT: toolFits = element == EDGE; break;
	case TRANSLATE_OUT: toolFits = element != OBJECT; break;
	case ROTATE: toolFits = element == OBJECT; break;
	case SCALE: toolFits = element != VERTEX; break;
	default: break;
	}
	if (!toolFits) {
		// Switching with setAction would clear the selection that was just restored.
		actionParams.action = SELECT;
		actionParams.stage = 0;
		actionParams.ClearActionDirs();
		actionParams.ClearElements();
		enableAllElements();
		emit toolReset();
	}

	// The knife's before-copies must match the restored meshes.
	if (knifeSession) { knifeBegin(); }

	makeCurrent();
	renderer.UpdateGeometry();
	renderer.UpdateTransforms();
	renderer.UpdateSelection(selectionManager);
	renderer.ClearHover();
	updateGizmos();
	update();

	emit meshCountChanged(scene.MeshCount());
	emit elementChanged(element);
	emit selectionChanged(-1);
	for (const SelectionItem& item : selectionManager.getSelectedItems()) {
		if (!item.isReferenceImage() && item.meshId < scene.MeshCount()) {
			emit selectionChanged(static_cast<int>(item.meshId));
		}
	}
	emitSelectionChanged();
	emit displaySettingsChanged();
}

int Viewport::getMeshCount() {
	return scene.MeshCount();
}

const std::vector<string>& Viewport::getNames() const {
	return scene.Names();
}

void Viewport::setName(int index, std::string name) {
	scene.setName(index, name);
}
