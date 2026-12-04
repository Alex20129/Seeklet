#include <cmath>
#include <QDir>
#include "main.hpp"
#include "indexer.hpp"

#ifndef NDEBUG
void Indexer::printPageMetadata(const PageMetadata &page_md)
{
	qDebug() << "==[ page metadata ]==";
	qDebug() << "title:" << page_md.title;
	qDebug() << "url:" << page_md.url;
	qDebug() << "timeStamp:" << page_md.timeStamp.toString();
	qDebug() << "contentHash:"
		<< QByteArray::fromRawData((char *)&page_md.contentHash.second, 8).toHex()
		<< QByteArray::fromRawData((char *)&page_md.contentHash.first, 8).toHex();
	qDebug() << "words:";
	QHash<Hash64, quint64>::const_iterator pageTfIt;
	for(pageTfIt=page_md.tfAsHashes.constBegin(); pageTfIt != page_md.tfAsHashes.constEnd(); pageTfIt++)
	{
		Hash64 wordHash=pageTfIt.key();
		quint64 wordTf=pageTfIt.value();
		const QString &word=mDictionaryLookupTable.value(wordHash);
		qDebug() << word << wordTf;
	}
}
#endif

Indexer::Indexer(QObject *parent) : QObject(parent)
{
	setDatabaseDirectory(gSettings->databaseDirectory());
}

Indexer::~Indexer()
{
	this->clear();
}

void Indexer::clear()
{
	qDeleteAll(mIndexByContentHash);
	mIndexByContentHash.clear();
	mIndexByUrlHash.clear();
	mTableOfContents.clear();
	mDictionaryLookupTable.clear();
	mIndexedWordCount=0;
}

void Indexer::setDatabaseDirectory(const QString &database_directory)
{
	mDatabaseDirectory=database_directory;
	if(!mDatabaseDirectory.isEmpty())
	{
		QDir dir(mDatabaseDirectory);
		if(!dir.exists())
		{
			if(!dir.mkpath("."))
			{
				mDatabaseDirectory.clear();
			}
		}
	}
}

void Indexer::merge(const Indexer &other)
{
	if(this==&other)
	{
		return;
	}

	QHash<Hash128, PageMetadata *>::const_iterator cHashIt;
	for(cHashIt=other.mIndexByContentHash.constBegin(); cHashIt != other.mIndexByContentHash.constEnd(); cHashIt++)
	{
		const PageMetadata *pageMetaDataPtr=cHashIt.value();
		if(nullptr!=pageMetaDataPtr)
		{
			addPage(*pageMetaDataPtr, other.mDictionaryLookupTable);
		}
	}
}

const PageMetadata *Indexer::getPageMetadataByContentHash(const Hash128 &content_hash) const
{
	const PageMetadata *page=mIndexByContentHash.value(content_hash, nullptr);
	return page;
}

const PageMetadata *Indexer::getPageMetadataByUrlHash(const Hash128 &url_hash) const
{
	const PageMetadata *page=mIndexByUrlHash.value(url_hash, nullptr);
	return page;
}

QVector<const PageMetadata *> Indexer::searchPagesByWords(QStringList words) const
{
	QVector<const PageMetadata *> searchResults;
	if(words.isEmpty())
	{
		return searchResults;
	}
	Hash64 smallestSetKey=0;
	QString smallestSetWord;
	qsizetype smallestSetSize=INT64_MAX;
	for(const QString &word : words)
	{
		Hash64 wordHash=xorshiftstar_hash_64(word.toUtf8());
		if(!mTableOfContents.contains(wordHash))
		{
			return searchResults;
		}
		if(mTableOfContents[wordHash].size() < smallestSetSize)
		{
			smallestSetSize=mTableOfContents[wordHash].size();
			smallestSetKey=wordHash;
			smallestSetWord=word;
		}
	}
	if(smallestSetWord.isEmpty())
	{
		return searchResults;
	}
	words.removeAll(smallestSetWord);
	QSet<Hash128> pageSubsetIntersection=mTableOfContents[smallestSetKey];
	for(const QString &word : words)
	{
		Hash64 wordHash=xorshiftstar_hash_64(word.toUtf8());
		const QSet<Hash128> &pageSubset=mTableOfContents[wordHash];
		pageSubsetIntersection.intersect(pageSubset);
		if(pageSubsetIntersection.isEmpty())
		{
			return searchResults;
		}
	}
	for(Hash128 hash : pageSubsetIntersection)
	{
		const PageMetadata *searchResult=mIndexByContentHash.value(hash, nullptr);
		if(nullptr!=searchResult)
		{
			searchResults.append(searchResult);
		}
	}
	return searchResults;
}

double Indexer::calculateBm25Score(const PageMetadata *page, const QStringList &words) const
{
	double score=0.0;
	if(page==nullptr || page->wordsTotal==0 || mIndexedWordCount==0 || words.isEmpty())
	{
		return score;
	}
	constexpr double k1=1.2;
	constexpr double b=0.75;
	const double pagesTotal=mIndexByContentHash.size();
	if(pagesTotal<1.0)
	{
		return score;
	}
	const double averageLength=mIndexedWordCount/pagesTotal;
	const double lengthNorm=k1*(1.0-b+b*page->wordsTotal/averageLength);
	for(const QString &word : words)
	{
		const Hash64 hash=xorshiftstar_hash_64(word.toUtf8());
		const double frequency=page->tfAsHashes.value(hash, 0);
		const QHash<Hash64, QSet<Hash128>>::const_iterator posting=mTableOfContents.constFind(hash);
		if(frequency>0.0 && posting!=mTableOfContents.constEnd())
		{
			const double df=posting.value().size();
			const double idf=std::log1p((pagesTotal-df+0.5)/(df+0.5));
			score+=idf*frequency/(frequency+lengthNorm);
		}
	}
	return score;
}

double Indexer::calculateTfIdfScore(const Hash128 &content_hash, const QStringList &words) const
{
	const PageMetadata *pagePtr=mIndexByContentHash.value(content_hash, nullptr);
	double totalScore=calculateTfIdfScore(pagePtr, words);
	return totalScore;
}

double Indexer::calculateTfIdfScore(const PageMetadata *page, const QStringList &words) const
{
	double totalScore=0.0;
	for(const QString &word : words)
	{
		totalScore += calculateTfIdfScore(page, word);
	}
	return totalScore;
}

double Indexer::calculateTfIdfScore(const Hash128 &content_hash, const QString &word) const
{
	const PageMetadata *pagePtr=mIndexByContentHash.value(content_hash, nullptr);
	double score=calculateTfIdfScore(pagePtr, word);
	return score;
}

double Indexer::calculateTfIdfScore(const PageMetadata *page, const QString &word) const
{
	if(nullptr==page)
	{
		return 0.0;
	}
	if(page->wordsTotal==0)
	{
		return 0.0;
	}
	double pageWordsTotal=page->wordsTotal;
	Hash64 wordHash=xorshiftstar_hash_64(word.toUtf8());
	if(page->tfAsHashes.value(wordHash, 0)==0)
	{
		return 0.0;
	}
	double tfNormalized=page->tfAsHashes.value(wordHash, 0);
	tfNormalized/=pageWordsTotal;
	if(!mTableOfContents.contains(wordHash))
	{
		return 0.0;
	}
	const QSet<Hash128> &pageSubset=mTableOfContents[wordHash];
	if(pageSubset.isEmpty())
	{
		return 0.0;
	}
	double df=pageSubset.size();
	double pagesTotal=mIndexByContentHash.size();
	double idf=std::log(pagesTotal / df);
	return (tfNormalized*idf);
}

void Indexer::sortPagesByTfIdfScore(QVector<const PageMetadata *> &pages, const QStringList &words) const
{
	sortPages(pages, words, RankingMethod::TfIdf);
}

void Indexer::sortPagesByBm25Score(QVector<const PageMetadata *> &pages, const QStringList &words) const
{
	sortPages(pages, words, RankingMethod::Bm25);
}

void Indexer::sortPages(QVector<const PageMetadata *> &pages, const QStringList &words, RankingMethod method) const
{
	if(pages.isEmpty())
	{
		return;
	}
	if(words.isEmpty())
	{
		return;
	}
	qsizetype numOfPages=pages.size();
	QVector<ScoredPage> scoredPages;
	scoredPages.reserve(numOfPages);
	for(const PageMetadata *page : pages)
	{
		double score;
		switch (method)
		{
			default:
			case RankingMethod::TfIdf:
			{
				score=calculateTfIdfScore(page, words);
				break;
			}
			case RankingMethod::Bm25:
			{
				score=calculateBm25Score(page, words);
				break;
			}
		}
		scoredPages.append({score, page});
	}
	std::sort(scoredPages.begin(), scoredPages.end(), pageScoreComparator);
	pages.clear();
	pages.reserve(numOfPages);
	for(const ScoredPage &sp : scoredPages)
	{
		pages.append(sp.page);
	}
}

void Indexer::addPage(const PageMetadata &page_metadata, const QHash<Hash64, QString> &dictionary)
{
	if(!page_metadata.isValid())
	{
		return;
	}
	const Hash128 newUrlHash=xorshiftstar_hash_128(page_metadata.url);
	PageMetadata *pageMDbyUrl=mIndexByUrlHash.value(newUrlHash, nullptr);
	PageMetadata *pageMDbyContent=mIndexByContentHash.value(page_metadata.contentHash, nullptr);
	if(pageMDbyUrl && pageMDbyUrl->timeStamp>page_metadata.timeStamp)
	{
		return;
	}
	if(pageMDbyContent && pageMDbyContent->timeStamp>page_metadata.timeStamp)
	{
		return;
	}
	if(pageMDbyContent && pageMDbyContent->url==page_metadata.url && pageMDbyContent->tfAsHashes==page_metadata.tfAsHashes)
	{
		pageMDbyContent->timeStamp=page_metadata.timeStamp;
		return;
	}
	QHash<Hash64, quint64>::const_iterator pageTfIt;
	for(pageTfIt=page_metadata.tfAsHashes.constBegin(); pageTfIt != page_metadata.tfAsHashes.constEnd(); pageTfIt++)
	{
		Hash64 wordHash=pageTfIt.key();
		quint64 wordTf=pageTfIt.value();
		if(dictionary.contains(wordHash) && !dictionary.value(wordHash).isEmpty() && wordTf>0)
		{
			continue;
		}
		else
		{
			return;
		}
	}
	PageMetadata *newPageMetaData=new PageMetadata(page_metadata);
	if(pageMDbyUrl!=pageMDbyContent)
	{
		deletePage(pageMDbyUrl);
	}
	deletePage(pageMDbyContent);
	for(pageTfIt=newPageMetaData->tfAsHashes.constBegin(); pageTfIt != newPageMetaData->tfAsHashes.constEnd(); pageTfIt++)
	{
		Hash64 wordHash=pageTfIt.key();
		mDictionaryLookupTable.insert(wordHash, dictionary.value(wordHash));
		mTableOfContents[wordHash].insert(newPageMetaData->contentHash);
	}
	mIndexByUrlHash.insert(newUrlHash, newPageMetaData);
	mIndexByContentHash.insert(newPageMetaData->contentHash, newPageMetaData);
	mIndexedWordCount+=newPageMetaData->wordsTotal;
}

void Indexer::deletePageByUrl(const QByteArray &url)
{
	PageMetadata *page=mIndexByUrlHash.value(xorshiftstar_hash_128(url), nullptr);
	deletePage(page);
}

void Indexer::deletePage(PageMetadata *page_metadata)
{
	if(nullptr==page_metadata)
	{
		return;
	}
	Hash128 contentHash=page_metadata->contentHash;
	Hash128 urlHash=xorshiftstar_hash_128(page_metadata->url);
	mIndexedWordCount-=page_metadata->wordsTotal;
	mIndexByContentHash.remove(contentHash);
	mIndexByUrlHash.remove(urlHash);
	QHash<Hash64, quint64>::const_iterator wordHashIt;
	for(wordHashIt=page_metadata->tfAsHashes.constBegin(); wordHashIt != page_metadata->tfAsHashes.constEnd(); wordHashIt++)
	{
		Hash64 wordHash=wordHashIt.key();
		QHash<Hash64, QSet<Hash128>>::iterator tocIt=mTableOfContents.find(wordHash);
		if(tocIt != mTableOfContents.end())
		{
			tocIt.value().remove(contentHash);
			if(tocIt.value().isEmpty())
			{
				mTableOfContents.erase(tocIt);
				mDictionaryLookupTable.remove(wordHash);
			}
		}
	}
	delete page_metadata;
}


void Indexer::save()
{
	qDebug("Indexer::save");
	if(mDatabaseDirectory.isEmpty())
	{
		return;
	}
	QDir dbDir(mDatabaseDirectory);

	quint64 dataStreamVersion=QDataStream::Qt_6_0;
	QString dltFilePath=dbDir.filePath("index_dlt.dat");
	QString mdFilePath=dbDir.filePath("index_md.dat");

	QFile dltFile(dltFilePath);
	if(dltFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		qsizetype dltSize=mDictionaryLookupTable.size();
		QDataStream dltFileStream(&dltFile);
		dltFileStream.setVersion(QDataStream::Qt_6_0);
		dltFileStream << dataStreamVersion;
		dltFileStream << dltSize;
		dltFileStream << mDictionaryLookupTable;
		dltFile.close();
		qInfo() << "Dictionary lookup table has been saved successfully:" << mDictionaryLookupTable.size() << "records saved.";
	}
	else
	{
		qWarning() << "Failed to open" << dltFilePath << "for writing";
	}

	QFile mdFile(mdFilePath);
	if(mdFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		qsizetype numOfPages=mIndexByContentHash.size();
		QDataStream mdFileStream(&mdFile);
		mdFileStream.setVersion(QDataStream::Qt_6_0);
		mdFileStream << dataStreamVersion;
		mdFileStream << numOfPages;
		QHash<Hash128, PageMetadata *>::const_iterator cHashIt;
		for(cHashIt=mIndexByContentHash.constBegin(); cHashIt!=mIndexByContentHash.constEnd(); cHashIt++)
		{
			const PageMetadata *pageMDPtr=cHashIt.value();
			if(nullptr!=pageMDPtr)
			{
				pageMDPtr->writeToStream(mdFileStream);
			}
		}
		mdFile.close();
		qInfo() << "Metadata has been saved successfully:" << mIndexByContentHash.size() << "records saved.";
	}
	else
	{
		qWarning() << "Failed to open" << mdFilePath << "for writing";
	}
}

void Indexer::load()
{
	qDebug("Indexer::load");
	if(mDatabaseDirectory.isEmpty())
	{
		return;
	}
	QDir dbDir(mDatabaseDirectory);

	quint64 dataStreamVersion;
	QString dltFilePath=dbDir.filePath("index_dlt.dat");
	QString mdFilePath=dbDir.filePath("index_md.dat");

	this->clear();

	QHash<Hash64, QString> storedDictionary;
	QFile dltFile(dltFilePath);
	if(dltFile.open(QIODevice::ReadOnly))
	{
		qsizetype dltSize;
		QDataStream dltFileStream(&dltFile);
		dltFileStream.setVersion(QDataStream::Qt_6_0);
		dltFileStream >> dataStreamVersion;
		if(dataStreamVersion==(quint64)(QDataStream::Qt_6_0))
		{
			dltFileStream >> dltSize;
			if(dltSize>0)
			{
				dltFileStream >> storedDictionary;
				if(storedDictionary.size()==dltSize)
				{
					mTableOfContents.reserve(dltSize);
					mDictionaryLookupTable.reserve(dltSize);
					qInfo() << "Read dictionary entries:" << dltSize;
				}
				else
				{
					qWarning() << "Warning:" << dltSize << "dictionary entries was expected, but" <<
						storedDictionary.size() << "has been loaded.";
					qWarning()<< "Dictionary file possibly corrupted:" << dltFilePath;
				}
			}
		}
		else
		{
			qWarning() << "Unknown file version. Cannot load data from:" << dltFilePath;
		}
		dltFile.close();
	}
	else
	{
		qWarning() << "Failed to open" << dltFilePath << "for reading";
	}

	QFile mdFile(mdFilePath);
	if(mdFile.open(QIODevice::ReadOnly))
	{
		qsizetype numOfPages;
		QDataStream mdFileStream(&mdFile);
		mdFileStream.setVersion(QDataStream::Qt_6_0);
		mdFileStream >> dataStreamVersion;
		if(dataStreamVersion==(quint64)(QDataStream::Qt_6_0))
		{
			mdFileStream >> numOfPages;
			mIndexByContentHash.reserve(numOfPages);
			mIndexByUrlHash.reserve(numOfPages);
			for(qsizetype page=0; page<numOfPages; page++)
			{
				PageMetadata newPageMetadata;
				newPageMetadata.readFromStream(mdFileStream);
				addPage(newPageMetadata, storedDictionary);
			}
			if(mIndexByContentHash.size()==numOfPages)
			{
				qInfo() << "Metadata has been loaded successfully:" << mIndexByContentHash.size() << "new records.";
			}
			else
			{
				qWarning() << "Warning:" << numOfPages << "metadata records was expected, but" <<
					mIndexByContentHash.size() << "has been loaded.";
				qWarning()<< "Metadata file possibly corrupted:" << mdFilePath;
			}
		}
		else
		{
			qWarning() << "Unknown file version. Cannot load data from:" << mdFilePath;
		}
		mdFile.close();
	}
	else
	{
		qWarning() << "Failed to open" << mdFilePath << "for reading";
	}
}

void Indexer::searchTest()
{
	qDebug("Indexer::searchTest");
	uint64_t WIP; // For test&debug purpose only.
#ifndef NDEBUG
	QStringList query;
	// query.append("office");
	// query.append("business");
	query.append("grey");
	query.append("suit");
	// query.append("hoodie");
	// query.append("wedding");
	// query.append("dress");
	QVector<const PageMetadata *> searchResults=this->searchPagesByWords(query);
	sortPagesByBm25Score(searchResults, query);
	QFile searchResultFile(QString("search_result.html"));
	if(searchResultFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		searchResultFile.write("<html>\n");
		for(const PageMetadata *pageMDPtr : searchResults)
		{
			printPageMetadata(*pageMDPtr);
			searchResultFile.write("<a href=\"");
			searchResultFile.write(pageMDPtr->url.toStdString().data());
			searchResultFile.write("\">");
			searchResultFile.write(pageMDPtr->title.toStdString().data());
			searchResultFile.write("</a><br>\n");
		}
		searchResultFile.write("</html>\n");
		searchResultFile.close();
	}
#endif
}
