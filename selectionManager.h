#ifndef _ABC3D_SELECTION_MANAGER_H_
#define _ABC3D_SELECTION_MANAGER_H_

#include <unordered_map>
#include "scene.h"
#include "helper.h"

#undef max

enum Element { OBJECT, FACE, EDGE, VERTEX };

enum class SelectionTargetType : uint8_t {
	Mesh,
	ReferenceImage
};

struct SelectionItem {
	uint meshId;
	uint componentId;

	bool isValid() const { return componentId != MAX_UINT && meshId != MAX_UINT; }

	bool operator==(const SelectionItem& other) const {
		return meshId == other.meshId && componentId == other.componentId;
	}
};

template<>
struct std::hash<SelectionItem> {
	size_t operator()(const SelectionItem& item) const noexcept {
		size_t value = std::hash<uint64_t>{}(packUints(item.meshId, item.componentId));
		return value;
	}
};

// must be power of 2 and absolutely cannot be larger than 256
#define MAX_REFERENCE_IMAGES 16

class SelectionManager {
private:
	Element activeElement;
	std::unordered_map<uint, uint> meshMap;
	std::unordered_map<SelectionItem, uint> itemMap;
	std::vector<SelectionItem> selectedItems;
	uint8_t imgBuf[MAX_REFERENCE_IMAGES / 8];
	uint8_t imgCount = 0;

	bool additive = false;
	// Should override additive so that always adding to selection in this mode.
	bool additiveMode = false;

	// do not call if item is not added
	void deleteItem(const SelectionItem& item) {
		uint itemIndex = itemMap[item];
		itemMap[selectedItems.back()] = itemIndex;

		std::swap(selectedItems[itemIndex], selectedItems.back());
		itemMap.erase(item);
		selectedItems.pop_back();

		uint meshItemCount = --meshMap[item.meshId];
		if (meshItemCount == 0) {
			meshMap.erase(item.meshId);
		}
	}

	// only call if item is not already added
	void addItem(const SelectionItem& item) {

		itemMap[item] = selectedItems.size();
		selectedItems.push_back(item);

		if (meshMap.count(item.meshId)) {
			++meshMap[item.meshId];
		}
		else {
			meshMap[item.meshId] = 1;
		}
	}

	bool getImage(uint8_t img) const {
		if (img > MAX_REFERENCE_IMAGES / 8) { return false; }
		uint8_t index = img / 8;
		uint8_t bit = img % 8;
		return (imgBuf[index] >> bit) & 1;
	}

	bool setImage(uint8_t img) {
		if (img > MAX_REFERENCE_IMAGES / 8) { return false; }
		uint8_t index = img / 8;
		uint8_t bit = img % 8;

		if ((imgBuf[index] >> bit) & 1) { return false; }
		++imgCount;

		imgBuf[index] |= (1 << bit);
		return true;
	}

	bool resetImage(uint8_t img) {
		if (img > MAX_REFERENCE_IMAGES / 8) { return false; }
		uint8_t index = img / 8;
		uint8_t bit = img % 8;

		if (!((imgBuf[index] >> bit) & 1)) { return false; }
		--imgCount;

		imgBuf[index] &= ~(1 << bit);
		return true;
	}

	SelectionItem lastSelected = { MAX_UINT, MAX_UINT };

public:
	/// <summary>
	/// Constructor
	/// </summary>
	/// <param name="defaultType"> The default element type to select. </param>
	SelectionManager(Element defaultType = OBJECT) : activeElement(defaultType) {
		for (uint8_t i = 0; i < MAX_REFERENCE_IMAGES / 2; ++i) { imgBuf[i] = 0; }
	}

	/// <summary>
	/// Returns the current element type that is selectable.
	/// </summary>
	/// <returns> The currently active element type. </returns>
	Element getActiveElement() const { return activeElement; }

	void DowngradeObjectSelection(Element newType, const Scene& scene, const std::vector<SelectionItem>& old) {
		switch (newType) {
		case FACE:
		{
			for (const SelectionItem& item : old) {
				if (item.meshId >= scene.MeshCount()) { continue; }

				const HalfEdgeMesh& mesh = *scene[item.meshId];

				SelectionItem faceItem = item;

				for (uint i = 0; i < uint(mesh.FaceCount()); ++i) {
					if (mesh.FaceIsNull(i)) { continue; }
					faceItem.componentId = i;
					if (!itemMap.count(faceItem)) { addItem(faceItem); }
				}
			}
			break;
		}
		case EDGE:
		{
			for (const SelectionItem& item : old) {
				if (item.meshId >= scene.MeshCount()) { continue; }

				const HalfEdgeMesh& mesh = *scene[item.meshId];

				SelectionItem edgeItem = item;

				for (uint i = 0; i < uint(mesh.EdgeCount()); ++i) {
					if (mesh.EdgeIsNull(i)) { continue; }
					edgeItem.componentId = i;
					if (!itemMap.count(edgeItem)) { addItem(edgeItem); }
				}
			}
			break;
		}
		case VERTEX:
		{
			for (const SelectionItem& item : old) {
				if (item.meshId >= scene.MeshCount()) { continue; }

				const HalfEdgeMesh& mesh = *scene[item.meshId];

				SelectionItem vertItem = item;

				for (uint i = 0; i < uint(mesh.VertexCount()); ++i) {
					if (mesh.VertexIsNull(i)) { continue; }
					vertItem.componentId = i;
					if (!itemMap.count(vertItem)) { addItem(vertItem); }
				}
			}
			break;
		}
		}
	}

	void DowngradeFaceSelection(Element newType, const Scene& scene, const std::vector<SelectionItem>& old) {
		std::vector<uint> components; components.reserve(10);
		switch (newType) {
		case EDGE:
		{
			for (const SelectionItem& item : old) {
				if (item.meshId >= scene.MeshCount() || item.componentId >= scene[item.meshId]->FaceCount()) {
					continue;
				}

				scene[item.meshId]->GetFaceLogicalEdges(item.componentId, components);

				SelectionItem edgeItem = item;

				for (uint component : components) {
					edgeItem.componentId = component;
					if (!itemMap.count(edgeItem)) { addItem(edgeItem); }
				}

				components.clear();
			}
			break;
		}
		case VERTEX:
		{
			for (const SelectionItem& item : old) {
				if (item.meshId >= scene.MeshCount() || item.componentId >= scene[item.meshId]->FaceCount()) {
					continue;
				}

				scene[item.meshId]->GetFaceVertices(item.componentId, components);

				SelectionItem vertItem = item;

				for (uint component : components) {
					vertItem.componentId = component;
					if (!itemMap.count(vertItem)) { addItem(vertItem); }
				}

				components.clear();
			}
			break;
		}
		}
	}

	void DowngradeEdgeSelection(const Scene& scene, const std::vector<SelectionItem>& old) {
		for (const SelectionItem& item : old) {
			if (item.meshId >= scene.MeshCount() || item.componentId >= scene[item.meshId]->EdgeCount()) {
				continue;
			}

			HalfEdgeMesh::HalfEdge edge = scene[item.meshId]->GetEdge(item.componentId);

			SelectionItem vertItem = item;

			vertItem.componentId = edge.orig;
			if (!itemMap.count(vertItem)) { addItem(vertItem); }

			vertItem.componentId = edge.dest;
			if (!itemMap.count(vertItem)) { addItem(vertItem); }
		}
	}

	/// <summary>
	/// Sets the active element type and clears previous selections.
	/// </summary>
	/// <param name="type"> The new selection element type. </param>
	void setActiveElement(Element type, const Scene& scene) { 
		if (activeElement == type) { return; }
		if (type < activeElement) { activeElement = type; clearSelection(); return; }

		std::vector<SelectionItem> old;

		itemMap.clear();
		meshMap.clear();
		selectedItems.swap(old);
		
		switch (activeElement) {
		case OBJECT:
			DowngradeObjectSelection(type, scene, old);
			break;
		case FACE:
			DowngradeFaceSelection(type, scene, old);
			break;
		case EDGE:
			DowngradeEdgeSelection(scene, old);
			break;
		}

		activeElement = type;
	}

	// Additive mode must override the temporary Ctrl-key state.
	bool isAdditive() const { return additive || additiveMode; }
	void setAdditive(bool additive) { this->additive = additive; }

	// Selection logic setting in UI. If additive mode is enabled, selection is
	// always additive even when Ctrl is not pressed.
	bool isAdditiveMode() const { return additiveMode; }
	void setAdditiveMode(bool additiveMode) { this->additiveMode = additiveMode; }

	/// <summary>
	/// Clears the list of selected items.
	/// </summary>
	void clearSelection() {
		itemMap.clear();
		meshMap.clear();
		selectedItems.clear();
		for (uint i = 0; i < MAX_REFERENCE_IMAGES / 2; ++i) { imgBuf[i] = 0; }
	}

	/// <summary>
	/// Returns the non-mutable list of selected items.
	/// </summary>
	/// <returns> The address of the list of selected items. </returns>
	const std::vector<SelectionItem>& getSelectedItems() const {
		return selectedItems;
	}

	bool selectMesh(uint meshId) {
		if (activeElement != OBJECT || meshMap.count(meshId)) { return false; }
		addItem({ meshId, MAX_UINT });
		return true;
	}

	bool selectReferenceImage(uint8_t imageId) {
		return setImage(imageId);
	}

	/// <summary>
	/// Checks a selection item and decides what to do with it.
	/// </summary>
	/// <param name="item"> A selection item at a point. </param>
	/// <param name="additive"> If the selection is additive or single. </param>
	bool processSelection(const SelectionItem& item) {
		if (!item.isValid()) {
			return false;
		}
		const bool effectiveAdditive = isAdditive();

		// if item contained
		if (itemMap.count(item) && (effectiveAdditive || selectedItems.size() == 1)) {
			deleteItem(item);
			return false;
		}
		
		if (!effectiveAdditive) {
			clearSelection();
		}
		
		addItem(item);
		return true;
	}

	bool processImageSelection(uint8_t img) {
		if (resetImage(img)) {
			return false;
		}

		if (!isAdditive()) {
			for (uint8_t i = 0; i < MAX_REFERENCE_IMAGES / 8; ++i) { imgBuf[i] = 0; }
		}

		setImage(img);
		return true;
	}

	bool Select(const SelectionItem& item) {
		if (!item.isValid()) { return false; }

		if (itemMap.count(item)) { lastSelected = { MAX_UINT, MAX_UINT }; return false; }

		if (!isAdditive()) { clearSelection(); }

		addItem(item);
		lastSelected = item;

		return true;
	}

	bool Deselect(const SelectionItem& item) {
		if (!item.isValid()) { return false; }

		if (!itemMap.count(item)) { return false; }

		if (lastSelected == item) { return false; }

		deleteItem(item);

		return true;
	}

	void addSelection(const SelectionItem& item) {
		if(!itemMap.count(item)){ addItem(item); }
	}

	uint itemCount() { return (uint) selectedItems.size(); }
	uint itemCount(uint meshId) {
		if (meshMap.count(meshId)) {
			return meshMap[meshId];
		}

		return 0;
	}

	uint meshCount() const { return uint(meshMap.size()); }

	/// <param name="meshId"> Id of the mesh being queried </param>
	/// <returns> True if contained false otherwise. </returns>
	bool hasSelectedMesh(uint meshId) const { return meshMap.count(meshId); }

	bool hasSelectedReferenceImage(uint8_t imageId) const {
		return getImage(imageId);
	}

	bool isSelected(uint meshId, uint elementId) const { return itemMap.count({ meshId, elementId }); }

	uint8_t image(uint8_t index) const {
		uint8_t currIndex = 0;
		for (uint8_t i = 0; i < MAX_REFERENCE_IMAGES / 8; ++i) {
			uint8_t base = i * 8;
			for (uint8_t bit = 0; bit < 8; ++bit) {
				uint8_t mask = 1 << bit;
				if (imgBuf[i] & mask) {
					if (currIndex == index) { return base + bit; }
					else { ++currIndex; }
				}
			}
		}
	}

	template <typename Callback>
	void forEachImage(Callback func) const {
		for (uint8_t i = 0; i < MAX_REFERENCE_IMAGES / 8; ++i) {
			uint8_t base = i * 8;
			for (uint8_t bit = 0; bit < 8; ++bit) {
				uint8_t mask = 1 << bit;
				if (imgBuf[i] & mask) { 
					if (!func(base + bit)) { return; }; 
				}
			}
		}
	}
};

#endif
