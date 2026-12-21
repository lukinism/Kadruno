#pragma once
#include "ChannelPlan.hpp"
#include <QAbstractListModel>
#include <QBitArray>

class ChannelPreview final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY contentsChanged)
    Q_PROPERTY(QString name READ name NOTIFY contentsChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY contentsChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(qint64 totalBytes READ totalBytes NOTIFY selectionChanged)
    Q_PROPERTY(int unknownSizes READ unknownSizes NOTIFY selectionChanged)
public:
    enum Role { Video=Qt::UserRole+1, Chosen };
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex &parent={}) const override { return parent.isValid() ? 0 : count(); }
    QHash<int,QByteArray> roleNames() const override { return {{Video,"video"},{Chosen,"chosen"}}; }
    QVariant data(const QModelIndex &index,int role) const override;
    int count() const { return m_plan.videos.size(); }
    QString name() const { return m_plan.channelName; }
    QString folder() const { return m_folder; }
    int selectedCount() const { return m_selected; }
    qint64 totalBytes() const { return m_bytes; }
    int unknownSizes() const { return m_unknown; }
    const ChannelPlanResult &plan() const { return m_plan; }
    bool chosen(int row) const { return m_chosen.testBit(row); }
    void load(ChannelPlanResult plan={},QString folder={});
    Q_INVOKABLE void setChosen(int row,bool selected);
    Q_INVOKABLE void setAll(bool selected);
signals:
    void contentsChanged();
    void selectionChanged();
private:
    void changeSelection(int row,bool selected);
    ChannelPlanResult m_plan;
    QString m_folder;
    QBitArray m_chosen;
    int m_selected=0,m_unknown=0;
    qint64 m_bytes=0;
};
