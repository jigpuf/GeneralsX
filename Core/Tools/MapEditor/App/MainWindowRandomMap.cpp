// GeneralsX @feature Cursor 22/12/2026 Random map dialog for WorldBuilderX.

#include "App/MainWindow.h"

#include "App/EngineClient.h"
#include "App/Language.h"
#include "Core/RandomMap.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <cstring>
#include <string>

namespace MapEditorApp
{

namespace
{

QString pickRandomTexture(const std::vector<MeTerrainInfo> &terrains, const char *preferred, const char *hint)
{
	for (const MeTerrainInfo &info : terrains)
		if (!info.blendEdge && std::strcmp(info.name, preferred) == 0)
			return QString::fromLatin1(info.name);
	for (const MeTerrainInfo &info : terrains)
		if (!info.blendEdge && QString::fromLatin1(info.name).contains(QLatin1String(hint), Qt::CaseInsensitive))
			return QString::fromLatin1(info.name);
	for (const MeTerrainInfo &info : terrains)
		if (!info.blendEdge)
			return QString::fromLatin1(info.name);
	return QString();
}

const MeTerrainInfo *terrainNamed(const std::vector<MeTerrainInfo> &terrains, const QString &name)
{
	for (const MeTerrainInfo &info : terrains)
		if (QString::fromLatin1(info.name) == name)
			return &info;
	return nullptr;
}

std::string pickTemplate(const std::vector<MeTemplateInfo> &catalog, const char *preferred, const char *contains)
{
	for (const MeTemplateInfo &info : catalog)
		if (std::strcmp(info.name, preferred) == 0)
			return info.name;
	for (const MeTemplateInfo &info : catalog)
		if (contains && std::strstr(info.name, contains))
			return info.name;
	return preferred;
}

std::string pickCivilian(const std::vector<MeTemplateInfo> &catalog)
{
	for (const MeTemplateInfo &info : catalog)
		if (std::strcmp(info.side, "Civilian") == 0 && info.sorting == 1)
			return info.name;
	return pickTemplate(catalog, "TechHospital", "Hospital");
}

std::string pickTree(const std::vector<MeTemplateInfo> &catalog, const char *preferred)
{
	const std::string exact = pickTemplate(catalog, preferred, nullptr);
	for (const MeTemplateInfo &info : catalog)
		if (exact == info.name)
			return exact;
	for (const MeTemplateInfo &info : catalog)
		if (info.sorting == 4 || info.sorting == 6)
			return info.name;
	return preferred;
}

} // namespace

void MainWindow::randomMapDialog()
{
	if (!confirmUnsavedChanges())
		return;
	QString error;
	if (!newMapOptions(QString(), &error))
	{
		toast(T("A random map needs the game data: %1").arg(error));
		return;
	}

	QDialog dialog(this);
	dialog.setObjectName(QStringLiteral("RandomMapWindow"));
	dialog.setWindowTitle(T("Generate Random Map"));
	auto *col = new QVBoxLayout(&dialog);
	auto *form = new QFormLayout;
	col->addLayout(form);

	auto *seedRow = new QHBoxLayout;
	auto *seed = new QLineEdit(QStringLiteral("1"));
	seed->setObjectName(QStringLiteral("RandomMapSeed"));
	auto *reroll = new QPushButton(T("Randomize"));
	seedRow->addWidget(seed, 1);
	seedRow->addWidget(reroll);
	form->addRow(T("Seed"), seedRow);
	connect(reroll, &QPushButton::clicked, &dialog, [seed] {
		seed->setText(QString::number(1 + (QDateTime::currentMSecsSinceEpoch() % 1000000)));
	});

	auto *players = new QComboBox;
	players->addItem(QStringLiteral("2"), 2);
	players->addItem(QStringLiteral("4"), 4);
	players->addItem(QStringLiteral("6"), 6);
	players->addItem(QStringLiteral("8"), 8);
	form->addRow(T("Players"), players);

	auto *size = new QComboBox;
	size->addItem(T("Small"), static_cast<int>(MapEditorCore::RandomSize::Small));
	size->addItem(T("Medium"), static_cast<int>(MapEditorCore::RandomSize::Medium));
	size->addItem(T("Large"), static_cast<int>(MapEditorCore::RandomSize::Large));
	size->setCurrentIndex(1);
	form->addRow(T("Map size"), size);

	auto *biome = new QComboBox;
	biome->addItem(T("Desert"), static_cast<int>(MapEditorCore::RandomBiome::Desert));
	biome->addItem(T("Temperate"), static_cast<int>(MapEditorCore::RandomBiome::Temperate));
	biome->addItem(T("Snow"), static_cast<int>(MapEditorCore::RandomBiome::Snow));
	biome->addItem(T("Urban"), static_cast<int>(MapEditorCore::RandomBiome::Urban));
	biome->setCurrentIndex(1);
	form->addRow(T("Biome"), biome);

	auto *symmetry = new QComboBox;
	symmetry->addItem(T("Mirror"), static_cast<int>(MapEditorCore::RandomSymmetry::Mirror));
	symmetry->addItem(T("Rotational"), static_cast<int>(MapEditorCore::RandomSymmetry::Rotational));
	symmetry->addItem(T("Organic"), static_cast<int>(MapEditorCore::RandomSymmetry::Organic));
	form->addRow(T("Symmetry"), symmetry);

	auto *hills = new QComboBox;
	hills->addItem(T("Flat"), static_cast<int>(MapEditorCore::RandomHills::Flat));
	hills->addItem(T("Moderate"), static_cast<int>(MapEditorCore::RandomHills::Moderate));
	hills->addItem(T("Hilly"), static_cast<int>(MapEditorCore::RandomHills::Hilly));
	hills->setCurrentIndex(1);
	form->addRow(T("Hills"), hills);

	auto *water = new QComboBox;
	water->addItem(T("None"), static_cast<int>(MapEditorCore::RandomWater::None));
	water->addItem(T("Center river with crossings"), static_cast<int>(MapEditorCore::RandomWater::River));
	water->addItem(T("Lakes"), static_cast<int>(MapEditorCore::RandomWater::Lakes));
	form->addRow(T("Water"), water);

	auto *resources = new QComboBox;
	resources->addItem(T("Standard"), static_cast<int>(MapEditorCore::RandomResources::Standard));
	resources->addItem(T("Rich"), static_cast<int>(MapEditorCore::RandomResources::Rich));
	form->addRow(T("Resources"), resources);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	buttons->button(QDialogButtonBox::Ok)->setText(T("Generate"));
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	col->addWidget(buttons);
	if (dialog.exec() != QDialog::Accepted)
		return;

	MapEditorCore::RandomMapOptions options;
	options.seed = MapEditorCore::randomMapSeed(seed->text().trimmed().toStdString());
	options.players = players->currentData().toInt();
	options.size = static_cast<MapEditorCore::RandomSize>(size->currentData().toInt());
	options.biome = static_cast<MapEditorCore::RandomBiome>(biome->currentData().toInt());
	options.symmetry = static_cast<MapEditorCore::RandomSymmetry>(symmetry->currentData().toInt());
	options.hills = static_cast<MapEditorCore::RandomHills>(hills->currentData().toInt());
	options.water = static_cast<MapEditorCore::RandomWater>(water->currentData().toInt());
	options.resources = static_cast<MapEditorCore::RandomResources>(resources->currentData().toInt());

	EngineClient &engine = EngineClient::instance();
	const char *groundHint = "Grass";
	const char *groundName = "GrassMediumType8";
	if (options.biome == MapEditorCore::RandomBiome::Desert)
	{
		groundHint = "Sand";
		groundName = "SandType1";
	}
	else if (options.biome == MapEditorCore::RandomBiome::Snow)
	{
		groundHint = "Snow";
		groundName = "SnowLargeType1";
	}
	else if (options.biome == MapEditorCore::RandomBiome::Urban)
	{
		groundHint = "Asphalt";
		groundName = "AsphaltType1";
	}
	const QString ground = pickRandomTexture(engine.terrains(), groundName, groundHint);
	const QString patch = pickRandomTexture(engine.terrains(), "DirtRoadType1", "Dirt");
	const QString cliff = pickRandomTexture(engine.terrains(), "CliffMediumType8", "Cliff");
	auto applyTexture = [&](const QString &name, std::string &outName, std::int32_t &tiles, std::int32_t &width) {
		outName = name.toStdString();
		if (const MeTerrainInfo *info = terrainNamed(engine.terrains(), name))
		{
			tiles = info->numTiles;
			width = info->width;
		}
	};
	applyTexture(ground, options.groundTexture, options.groundTiles, options.groundWidth);
	applyTexture(patch, options.patchTexture, options.patchTiles, options.patchWidth);
	applyTexture(cliff, options.cliffTexture, options.cliffTiles, options.cliffWidth);

	const std::vector<MeTemplateInfo> &catalog = engine.catalog();
	options.supplyTemplate = pickTemplate(catalog, "SupplyDock", "SupplyDock");
	options.oilTemplate = pickTemplate(catalog, "TechOilDerrick", "OilDerrick");
	options.hospitalTemplate = pickTemplate(catalog, "TechHospital", "Hospital");
	options.artilleryTemplate = pickTemplate(catalog, "TechArtilleryPlatform", "Artillery");
	options.reinforcementTemplate = pickTemplate(catalog, "TechReinforcementPad", "Reinforcement");
	options.civilianTemplate = pickCivilian(catalog);
	options.treeTemplate = pickTree(catalog, "TreePine");
	options.rockTemplate = pickTree(catalog, "TreePine");

	openNewMap(MapEditorCore::generateRandomMap(options));
}

} // namespace MapEditorApp
