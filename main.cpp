#include <QApplication>
#include <QTimer>
#include "main.hpp"
#include "crawler.hpp"
#include "indexer.hpp"

ConfigurationKeeper *gSettings=nullptr;

int main(int argc, char **argv)
{
	gSettings=new ConfigurationKeeper();
	if(gSettings->loadSettingsFromJsonFile("crawler.json")!=EXIT_SUCCESS)
	{
		fprintf(stderr, "Failed to load crawler settings.\n");
		return(EXIT_FAILURE);
	}

	if(gSettings->remoteDebuggingEnabled())
	{
		qputenv("QTWEBENGINE_REMOTE_DEBUGGING", QByteArray::number(gSettings->remoteDebuggingPort()));
	}

	QApplication seekletApp(argc, argv);

	Crawler *myCrawler=new Crawler();
	Indexer *myIndexer=new Indexer();

	QObject::connect(myCrawler, &Crawler::needToAddPage, myIndexer, &Indexer::addPage);
	QObject::connect(myCrawler, &Crawler::needToDeletePageByUrl, myIndexer, &Indexer::deletePageByUrl);
	QObject::connect(myCrawler, &Crawler::needToAddWord, myIndexer, &Indexer::addWord);
	QObject::connect(myCrawler, &Crawler::finished, myIndexer, &Indexer::save);
	QObject::connect(myCrawler, &Crawler::finished, &seekletApp, &QCoreApplication::quit);

	QTimer::singleShot(0, myIndexer, &Indexer::load);
	// QTimer::singleShot(0, myIndexer, &Indexer::searchTest);
	QTimer::singleShot(0, myCrawler, &Crawler::start);

	int appRetCode=seekletApp.exec();

	delete myIndexer;
	delete myCrawler;

	return(appRetCode);
}
