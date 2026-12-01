// qtstarbrowser.cpp
//
// Copyright (C) 2007-2008, Celestia Development Team
// celestia-developers@lists.sourceforge.net
//
// Star browser widget for Qt4 front-end.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#include "qtstarbrowser.h"

#include <algorithm>
#include <any>
#include <cassert>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <Eigen/Core>

#include <Qt>
#include <QtGlobal>
#include <QAbstractItemView>
#include <QAbstractTableModel>
#include <QCheckBox>
#include <QCollator>
#include <QCollatorSortKey>
#include <QColor>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QModelIndex>
#include <QPushButton>
#include <QRadioButton>
#include <QString>
#include <QStringView>
#include <QTreeView>
#include <QVariant>
#include <QVBoxLayout>

#include <celastro/date.h>
#include <celengine/astroobj.h>
#include <celengine/marker.h>
#include <celengine/selection.h>
#include <celengine/simulation.h>
#include <celengine/solarsys.h>
#include <celengine/star.h>
#include <celengine/starbrowser.h>
#include <celengine/stardb.h>
#include <celengine/univcoord.h>
#include <celengine/universe.h>
#include <celestia/celestiacore.h>
#include <celutil/color.h>
#include <celutil/flag.h>
#include <celutil/gettext.h>
#include <celutil/greek.h>
#include "qtcompareutil.h"
#include "qtcolorswatchwidget.h"
#include "qtmarkerutil.h"
#include "qtinfopanel.h"

namespace celestia::qt
{

namespace
{

struct UserData //NOSONAR
{
    UserData(const QString& _displayName,
             const QString& _spectralType,
             const QCollatorSortKey& _sortKey) :
        displayName(_displayName),
        spectralType(_spectralType),
        sortKey(_sortKey)
    {}

    QString displayName;
    QString spectralType;
    QCollatorSortKey sortKey;
};

} // end unnamed namespace

QValidator::State
SpectralTypeFilterValidator::validate(QString& input, int& /* pos */) const
{
    engine::SpectralTypeFilter filter;
    return filter.parse(input.toStdString())
        ? State::Acceptable
        : State::Intermediate;
}



class StarBrowser::StarTableModel : public QAbstractTableModel, public ModelHelper
{
public:
    static constexpr int NameColumn         = 0;
    static constexpr int DistanceColumn     = 1;
    static constexpr int AppMagColumn       = 2;
    static constexpr int AbsMagColumn       = 3;
    static constexpr int SpectralTypeColumn = 4;

    explicit StarTableModel(const Universe* universe);
    ~StarTableModel() override = default;

    void setFilter(engine::StarBrowser::Filter f) { m_starBrowser.setFilter(f); }
    void setSpectralTypeFilter(const engine::SpectralTypeFilter& f) { m_starBrowser.setSpectralTypeFilter(f); }

    // Methods from QAbstractTableModel
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    int rowCount(const QModelIndex& index) const override;
    int columnCount(const QModelIndex& index) const override;
    void sort(int column, Qt::SortOrder order) override;

    // Methods from ModelHelper
    Selection itemForInfoPanel(const QModelIndex&) override;

    void populate(const UniversalCoord& _observerPos,
                  double _now,
                  engine::StarBrowser::Comparison comparison);

    const Star* itemAtRow(unsigned int) const;

private:
    QCollator m_coll;
    engine::StarBrowser m_starBrowser;
    const Universe* m_universe;
    std::vector<engine::StarBrowserRecord> m_records;
};

StarBrowser::StarTableModel::StarTableModel(const Universe* _universe) :
    m_starBrowser(_universe, 1000),
    m_universe(_universe)
{
    m_coll.setNumericMode(true);
}

/****** Virtual methods from QAbstractTableModel *******/

// Override QAbstractTableModel::flags()
Qt::ItemFlags
StarBrowser::StarTableModel::flags(const QModelIndex& /*unused*/) const
{
    return static_cast<Qt::ItemFlags>(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
}

// Override QAbstractTableModel::data()
QVariant
StarBrowser::StarTableModel::data(const QModelIndex& index, int role) const
{
    int row = index.row();
    if (row < 0 || row >= static_cast<int>(m_records.size()))
    {
        // Out of range
        return QVariant();
    }

    const engine::StarBrowserRecord& record = m_records[row];

    switch (role)
    {
    case Qt::DisplayRole:
        switch (index.column())
        {
        case NameColumn:
            return std::any_cast<UserData>(&record.userData)->displayName;
        case DistanceColumn:
            return record.distance < 0.001f
                ? QString("%L1").arg(record.distance, 0, 'g')
                : QString("%L1").arg(record.distance, 2, 'f', 3);
        case AppMagColumn:
            return QString("%L1").arg(record.appMag, 0, 'f', 2);
        case AbsMagColumn:
            return QString("%L1").arg(record.star->getAbsoluteMagnitude(), 0, 'f', 2);
        case SpectralTypeColumn:
            return std::any_cast<UserData>(&record.userData)->spectralType;
        default:
            return QVariant();
        }

    case Qt::TextAlignmentRole:
        switch (index.column())
        {
        case DistanceColumn:
        case AppMagColumn:
        case AbsMagColumn:
            return static_cast<Qt::Alignment::Int>(Qt::AlignTrailing);
        default:
            return static_cast<Qt::Alignment::Int>(Qt::AlignLeading);
        }

    case Qt::ToolTipRole:
        if (index.column() == NameColumn)
        {
            auto hipCatNo = record.star->getIndex();
            if (auto hdCatNo = m_universe->getStarCatalog()->getNameDatabase()->crossIndex(StarCatalog::HenryDraper, hipCatNo);
                hdCatNo != AstroCatalog::InvalidIndex)
            {
                return QString("HD %1").arg(hdCatNo);
            }
        }
        [[fallthrough]];

    default:
        return QVariant();
    }
}

// Override QAbstractDataModel::headerData()
QVariant
StarBrowser::StarTableModel::headerData(int section, Qt::Orientation /* orientation */, int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();

    switch (section)
    {
    case 0:
        return QString(_("Name"));
    case 1:
        return QString(_("Distance (ly)"));
    case 2:
        return QString(_("App. mag"));
    case 3:
        return QString(_("Abs. mag"));
    case 4:
        return QString(_("Type"));
    default:
        return QVariant();
    }
}

// Override QAbstractDataModel::rowCount()
int
StarBrowser::StarTableModel::rowCount(const QModelIndex& /*unused*/) const
{
    return static_cast<int>(m_records.size());
}

// Override QAbstractDataModel::columnCount()
int
StarBrowser::StarTableModel::columnCount(const QModelIndex& /*unused*/) const
{
    return 5;
}

Selection
StarBrowser::StarTableModel::itemForInfoPanel(const QModelIndex& idx)
{
    return const_cast<Star*>(itemAtRow(static_cast<unsigned int>(idx.row())));
}

// Override QAbstractDataMode::sort()
void
StarBrowser::StarTableModel::sort(int column, Qt::SortOrder order)
{
    if (m_records.empty())
        return;

    SortOrderComparePredicate pred(order);
    switch (column)
    {
    case NameColumn:
        std::ranges::sort(m_records, pred, [](const auto& r) -> const auto& { return std::any_cast<UserData>(&r.userData)->sortKey; });
        break;
    case DistanceColumn:
        std::ranges::sort(m_records, pred, [](const auto& r) { return r.distance; });
        break;
    case AppMagColumn:
        std::ranges::sort(m_records, pred, [](const auto& r) { return r.appMag; });
        break;
    case AbsMagColumn:
        std::ranges::sort(m_records, pred, [](const auto& r) { return r.star->getAbsoluteMagnitude(); });
        break;
    case SpectralTypeColumn:
        std::ranges::sort(m_records, pred, [](const auto& r) -> const auto& { return std::any_cast<UserData>(&r.userData)->spectralType; });
        break;
    default:
        assert(0);
        return;
    }

    dataChanged(index(0, 0), index(static_cast<int>(m_records.size() - 1), 4));
}

void
StarBrowser::StarTableModel::populate(const UniversalCoord& _observerPos,
                                      double _now,
                                      engine::StarBrowser::Comparison comparison)
{
    m_starBrowser.setComparison(comparison);
    m_starBrowser.setPosition(_observerPos);
    m_starBrowser.setTime(_now);

    // Clear out the results of the previous populate() call
    if (!m_records.empty())
    {
        beginResetModel();
        m_records.clear();
        endResetModel();
    }

    m_starBrowser.populate(m_records);
    const StarDatabase* starDB = m_universe->getStarCatalog();
    fmt::basic_memory_buffer<char, 16> spectralTypeBuffer;
    for (auto& record : m_records)
    {
        auto name = starDB->getStarName(*record.star, true);
        spectralTypeBuffer.clear();
        fmt::format_to(std::back_inserter(spectralTypeBuffer), "{:d}", record.star->getSpectralType());
        record.userData.emplace<UserData>(QString::fromStdString(ReplaceGreekLetterAbbr(name)),
                                          QString::fromUtf8(spectralTypeBuffer.data(), spectralTypeBuffer.size()),
                                          m_coll.sortKey(QString::fromStdString(name)));
    }

    beginInsertRows(QModelIndex(), 0, static_cast<int>(m_records.size()));
    endInsertRows();
}

const Star*
StarBrowser::StarTableModel::itemAtRow(unsigned int row) const
{
    return row < m_records.size() ? m_records[row].star : nullptr;
}

StarBrowser::StarBrowser(CelestiaCore* _appCore, QWidget* parent, InfoPanel* _infoPanel) :
    QWidget(parent),
    appCore(_appCore),
    infoPanel(_infoPanel)
{
    treeView = new QTreeView();
    treeView->setRootIsDecorated(false);
    treeView->setAlternatingRowColors(true);
    treeView->setItemsExpandable(false);
    treeView->setUniformRowHeights(true);
    treeView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    treeView->setSortingEnabled(true);

    starModel = new StarTableModel(appCore->getSimulation()->getUniverse());
    treeView->setModel(starModel);

    treeView->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(treeView, SIGNAL(customContextMenuRequested(const QPoint&)),
            this, SLOT(slotContextMenu(const QPoint&)));

    connect(treeView->selectionModel(), SIGNAL(selectionChanged(const QItemSelection&, const QItemSelection&)),
            this, SLOT(slotSelectionChanged(const QItemSelection&, const QItemSelection&)));

    QVBoxLayout* layout = new QVBoxLayout();
    layout->addWidget(treeView);

    searchResultLabel = new QLabel("");
    layout->addWidget(searchResultLabel);

    QGroupBox* starGroup = new QGroupBox();
    QGridLayout* starGroupLayout = new QGridLayout();

    // Buttons to select filtering criterion for stars
    closestButton = new QRadioButton(_("Closest Stars"));
    connect(closestButton, SIGNAL(clicked()), this, SLOT(slotRefreshTable()));
    starGroupLayout->addWidget(closestButton, 0, 0);

    brightestButton = new QRadioButton(_("Brightest Stars"));
    connect(brightestButton, SIGNAL(clicked()), this, SLOT(slotRefreshTable()));
    starGroupLayout->addWidget(brightestButton, 0, 1);

    starGroup->setLayout(starGroupLayout);
    layout->addWidget(starGroup);

    closestButton->setChecked(true);

    // Additional filtering controls
    QGroupBox* filterGroup = new QGroupBox(_("Filter"));
    QGridLayout* filterGroupLayout = new QGridLayout();

    withPlanetsFilterBox = new QCheckBox(_("With Planets"));
    connect(withPlanetsFilterBox, SIGNAL(clicked()), this, SLOT(slotRefreshTable()));
    filterGroupLayout->addWidget(withPlanetsFilterBox, 0, 0);

    multipleFilterBox = new QCheckBox(_("Multiple Stars"));
    connect(multipleFilterBox, SIGNAL(clicked()), this, SLOT(slotUncheckBarycentersFilterBox()));

    barycentersFilterBox = new QCheckBox(_("Barycenters"));
    connect(barycentersFilterBox, SIGNAL(clicked()), this, SLOT(slotUncheckMultipleFilterBox()));

    filterGroupLayout->addWidget(multipleFilterBox, 1, 0);
    filterGroupLayout->addWidget(barycentersFilterBox, 1, 1);

    filterGroupLayout->addWidget(new QLabel(_("Spectral Type")), 0, 1);
    spectralTypeFilterBox = new QLineEdit();
    connect(spectralTypeFilterBox, SIGNAL(editingFinished()), this, SLOT(slotRefreshTable()));
    filterGroupLayout->addWidget(spectralTypeFilterBox, 0, 2);

    auto spectralTypeFilterValidator = new SpectralTypeFilterValidator(this);
    spectralTypeFilterBox->setValidator(spectralTypeFilterValidator);

    filterGroup->setLayout(filterGroupLayout);
    layout->addWidget(filterGroup);
    // End filtering controls

    QPushButton* refreshButton = new QPushButton(_("Refresh"));
    connect(refreshButton, SIGNAL(clicked()), this, SLOT(slotRefreshTable()));
    layout->addWidget(refreshButton);

    // Controls for marking selected objects
    QGroupBox* markGroup = new QGroupBox(_("Markers"));
    QGridLayout* markGroupLayout = new QGridLayout();

    QPushButton* markSelectedButton = new QPushButton(_("Mark Selected"));
    connect(markSelectedButton, SIGNAL(clicked()), this, SLOT(slotMarkSelected()));
    markSelectedButton->setToolTip(_("Mark stars selected in list view"));
    markGroupLayout->addWidget(markSelectedButton, 0, 0, 1, 2);

    QPushButton* unmarkSelectedButton = new QPushButton(_("Unmark Selected"));
    unmarkSelectedButton->setToolTip(_("Unmark stars selected in list view"));
    connect(unmarkSelectedButton, &QPushButton::clicked, this, &StarBrowser::slotUnmarkSelected);
    markGroupLayout->addWidget(unmarkSelectedButton, 0, 2, 1, 2);

    QPushButton* clearMarkersButton = new QPushButton(_("Clear Markers"));
    connect(clearMarkersButton, SIGNAL(clicked()), this, SLOT(slotClearMarkers()));
    clearMarkersButton->setToolTip(_("Remove all existing markers"));
    markGroupLayout->addWidget(clearMarkersButton, 0, 5, 1, 2);

    using namespace celestia;

    markerSymbolBox = new QComboBox();
    markerSymbolBox->setEditable(false);
    populateMarkerSymbolComboBox(markerSymbolBox);
    markerSymbolBox->setCurrentIndex(1);
    markerSymbolBox->setToolTip(_("Select marker symbol"));
    markGroupLayout->addWidget(markerSymbolBox, 1, 0);

    markerSizeBox = new QComboBox();
    markerSizeBox->setEditable(true);
    markerSizeBox->addItem("3", 3.0);
    markerSizeBox->addItem("5", 5.0);
    markerSizeBox->addItem("10", 10.0);
    markerSizeBox->addItem("20", 20.0);
    markerSizeBox->addItem("50", 50.0);
    markerSizeBox->addItem("100", 100.0);
    markerSizeBox->addItem("200", 200.0);
    markerSizeBox->setCurrentIndex(3);
    markerSizeBox->setToolTip(_("Select marker size"));
    markGroupLayout->addWidget(markerSizeBox, 1, 1);

    colorSwatch = new ColorSwatchWidget(QColor("cyan"));
    colorSwatch->setToolTip(_("Click to select marker color"));
    markGroupLayout->addWidget(colorSwatch, 1, 2);

    labelMarkerBox = new QCheckBox(_("Label"));
    markGroupLayout->addWidget(labelMarkerBox, 1, 3);

    markGroup->setLayout(markGroupLayout);
    layout->addWidget(markGroup);
    // End marking group

    slotRefreshTable();

    setLayout(layout);
}

/******* Slots ********/
void
StarBrowser::slotUncheckMultipleFilterBox()
{
    multipleFilterBox->setChecked(false);
    slotRefreshTable();
}

void
StarBrowser::slotUncheckBarycentersFilterBox()
{
    barycentersFilterBox->setChecked(false);
    slotRefreshTable();
}

void
StarBrowser::slotRefreshTable()
{
    UniversalCoord observerPos = appCore->getSimulation()->getActiveObserver()->getPosition();
    double now = appCore->getSimulation()->getTime();

    engine::StarBrowser::Comparison comparison = brightestButton->isChecked()
        ? engine::StarBrowser::Comparison::ApparentMagnitude
        : engine::StarBrowser::Comparison::Nearest;

    treeView->clearSelection();

    // Set up the filter
    auto filter = engine::StarBrowser::Filter::All;
    if (withPlanetsFilterBox->checkState() == Qt::Checked) { filter |= engine::StarBrowser::Filter::WithPlanets; }
    if (multipleFilterBox->checkState() == Qt::Checked) { filter |= engine::StarBrowser::Filter::Multiple; }
    if (barycentersFilterBox->checkState() != Qt::Checked) { filter |= engine::StarBrowser::Filter::Visible; }
    if (auto spFilter = spectralTypeFilterBox->text(); !spFilter.isEmpty())
    {
        engine::SpectralTypeFilter spectralTypeFilter;
        if (spectralTypeFilter.parse(spFilter.toStdString()))
        {
            starModel->setSpectralTypeFilter(spectralTypeFilter);
            filter |= engine::StarBrowser::Filter::SpectralType;
        }
    }

    starModel->setFilter(filter);

    starModel->populate(observerPos, now, comparison);

    treeView->resizeColumnToContents(StarTableModel::DistanceColumn);
    treeView->resizeColumnToContents(StarTableModel::AppMagColumn);
    treeView->resizeColumnToContents(StarTableModel::AbsMagColumn);

    QHeaderView* header = treeView->header();
    header->setSortIndicator(StarTableModel::DistanceColumn, Qt::AscendingOrder);

    searchResultLabel->setText(QString(_("%1 objects found")).arg(starModel->rowCount(QModelIndex())));
}

void
StarBrowser::slotContextMenu(const QPoint& pos)
{
    QModelIndex index = treeView->indexAt(pos);
    if (const Star* star = starModel->itemAtRow(static_cast<unsigned int>(index.row())); star)
    {
        Selection sel(const_cast<Star*>(star));
        emit selectionContextMenuRequested(treeView->mapToGlobal(pos), sel);
    }
}

void
StarBrowser::slotMarkSelected()
{
    using engine::MarkerRepresentation, engine::MarkerSymbol;
    bool labelMarker = labelMarkerBox->checkState() == Qt::Checked;
    bool convertOK = false;
    QVariant markerData = markerSymbolBox->itemData(markerSymbolBox->currentIndex());
    auto markerSymbol = static_cast<MarkerSymbol>(markerData.toInt(&convertOK));
    QVariant markerSize = markerSizeBox->itemData(markerSizeBox->currentIndex());
    auto size = static_cast<float>(markerSize.toInt(&convertOK));
    QColor markerColor = colorSwatch->color();
    Color color(markerColor.redF(),
                markerColor.greenF(),
                markerColor.blueF());

    Universe* universe = appCore->getSimulation()->getUniverse();
    const QItemSelectionModel* sm = treeView->selectionModel();
    for (int row = 0, nRows = starModel->rowCount(QModelIndex()); row < nRows; ++row)
    {
        if (!sm->isRowSelected(row, QModelIndex()))
            continue;

        const Star* star = starModel->itemAtRow(static_cast<unsigned int>(row));
        if (!star)
            continue;

        if (convertOK)
        {
            std::string label;
            if (labelMarker)
            {
                label = universe->getStarCatalog()->getStarName(*star);
                label = ReplaceGreekLetterAbbr(label);
            }

            // FIXME: unmark is required to change the marker representation
            Selection sel(const_cast<Star*>(star));
            universe->unmarkObject(sel, 1);
            universe->markObject(sel,
                                 MarkerRepresentation(markerSymbol, size, color, label),
                                 1);
        }
        else
        {
            universe->unmarkObject(const_cast<Star*>(star), 1);
        }
    }
}

void
StarBrowser::slotUnmarkSelected()
{
    QModelIndexList rows = treeView->selectionModel()->selectedRows();
    Universe* universe = appCore->getSimulation()->getUniverse();

    for (const auto &index : rows)
    {
        Selection sel = starModel->itemForInfoPanel(index);
        if (!sel.empty())
            universe->unmarkObject(sel, 1);
    }
}

void
StarBrowser::slotClearMarkers()
{
    appCore->getSimulation()->getUniverse()->unmarkAll();
}

void
StarBrowser::slotSelectionChanged(const QItemSelection& newSel, const QItemSelection& oldSel)
{
    if (infoPanel)
        infoPanel->updateHelper(starModel, newSel, oldSel);
}

} // end namespace celestia::qt
