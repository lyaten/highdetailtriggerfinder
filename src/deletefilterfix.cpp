#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <unordered_set>

using namespace geode::prelude;

namespace {
    GameObject* getSameTypeSelection(EditorUI* ui) {
        GameObject* representative = nullptr;
        int targetID = -1;

        std::unordered_set<GameObject*> objects;

        if (ui->m_selectedObject) {
            representative = ui->m_selectedObject;
            targetID = representative->m_objectID;
            objects.insert(representative);
        }

        if (ui->m_selectedObjects) {
            for (int i = 0; i < ui->m_selectedObjects->count(); i++) {
                auto obj = typeinfo_cast<GameObject*>(
                    ui->m_selectedObjects->objectAtIndex(i)
                );

                if (!obj)
                    return nullptr;

                if (!representative) {
                    representative = obj;
                    targetID = obj->m_objectID;
                }
                else if (obj->m_objectID != targetID) {
                    return nullptr;
                }

                objects.insert(obj);
            }
        }

        if (objects.size() < 2)
            return nullptr;

        return representative;
    }

    // Only recolor CCSprite children.
    // Do not change the ButtonSprite itself or any alpha values.
    void whitenSprites(CCNode* node) {
        if (!node)
            return;

        if (auto sprite = typeinfo_cast<CCSprite*>(node)) {
            sprite->setColor(ccColor3B{255, 255, 255});
        }

        auto children = node->getChildren();

        if (!children)
            return;

        for (int i = 0; i < children->count(); i++) {
            whitenSprites(
                typeinfo_cast<CCNode*>(children->objectAtIndex(i))
            );
        }
    }

    void fixButtonAppearance(CCMenuItemSpriteExtra* button) {
        if (!button)
            return;

        button->setEnabled(true);
        button->m_animationEnabled = true;

        // The ButtonSprite itself is deliberately untouched.
        // Only its CCSprite descendants are whitened.
        whitenSprites(button->getNormalImage());
        whitenSprites(button->getSelectedImage());
    }

    void fixBothButtons(EditorUI* ui) {
        // Bottom-right: Custom filter.
        fixButtonAppearance(ui->m_deleteFilterCustom);

        // Bottom-left: immediate Delete All.
        fixButtonAppearance(ui->m_deleteAllButton);
    }

    // Temporarily give vanilla a single-object selection so that
    // it updates both object preview sprites correctly.
    void updatePreviews(EditorUI* ui, GameObject* representative) {
        if (!representative)
            return;

        auto previousObject = ui->m_selectedObject;
        auto previousObjects = ui->m_selectedObjects;

        auto temporarySelection = CCArray::create();
        temporarySelection->addObject(representative);

        ui->m_selectedObject = representative;
        ui->m_selectedObjects = temporarySelection;

        ui->updateDeleteButtons();

        ui->m_selectedObject = previousObject;
        ui->m_selectedObjects = previousObjects;

        fixBothButtons(ui);
    }
}

class $modify(MultiSelectCustomDeleteFix, EditorUI) {

    void updateDeleteButtons() {
        if (!Mod::get()->getSettingValue<bool>(
            "fix-multi-custom-delete"
        )) {
            EditorUI::updateDeleteButtons();
            return;
        }

        auto representative = getSameTypeSelection(this);

        if (!representative) {
            EditorUI::updateDeleteButtons();
            return;
        }

        updatePreviews(this, representative);
    }

    void updateButtons() {
        EditorUI::updateButtons();

        if (!Mod::get()->getSettingValue<bool>(
            "fix-multi-custom-delete"
        ))
            return;

        if (auto representative = getSameTypeSelection(this)) {
            fixBothButtons(this);
        }
    }

    // Bottom-right: Custom Select Filter.
    void onUpdateDeleteFilter(CCObject* sender) {
        if (!Mod::get()->getSettingValue<bool>(
            "fix-multi-custom-delete"
        )) {
            EditorUI::onUpdateDeleteFilter(sender);
            return;
        }

        auto representative = getSameTypeSelection(this);

        if (!representative) {
            EditorUI::onUpdateDeleteFilter(sender);
            return;
        }

        auto previous = m_selectedObject;
        m_selectedObject = representative;

        // Preserve vanilla filter behavior.
        EditorUI::onUpdateDeleteFilter(sender);

        m_selectedObject = previous;

        fixBothButtons(this);
    }

    // Bottom-left: Delete All immediately.
    void onDeleteSelectedType(CCObject* sender) {
        if (!Mod::get()->getSettingValue<bool>(
            "fix-multi-custom-delete"
        )) {
            EditorUI::onDeleteSelectedType(sender);
            return;
        }

        auto representative = getSameTypeSelection(this);

        if (!representative) {
            EditorUI::onDeleteSelectedType(sender);
            return;
        }

        // Preserve vanilla immediate-delete behavior.
        m_selectedObject = representative;
        EditorUI::onDeleteSelectedType(sender);
    }
};
