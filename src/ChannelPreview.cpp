#include "ChannelPreview.hpp"
#include <utility>

QVariant ChannelPreview::data(const QModelIndex &index,int role) const {
    if (!index.isValid() || index.row()>=count()) return {};
    if (role==Video) return m_plan.videos.at(index.row());
    if (role==Chosen) return chosen(index.row());
    return {};
}

void ChannelPreview::load(ChannelPlanResult plan,QString folder) {
    beginResetModel();
    m_plan=std::move(plan);
    m_folder=std::move(folder);
    m_chosen=QBitArray(count());
    m_selected=m_unknown=0;
    m_bytes=0;
    for (int i=0;i<count();++i) changeSelection(i,true);
    endResetModel();
    emit contentsChanged();
    emit selectionChanged();
}

void ChannelPreview::changeSelection(int row,bool selected) {
    if (chosen(row)==selected) return;
    m_chosen.setBit(row,selected);
    const auto bytes=m_plan.videos.at(row).toMap().value("bytes").toLongLong();
    const int delta=selected ? 1 : -1;
    m_selected+=delta;
    if (bytes>0) m_bytes+=delta*bytes;
    else m_unknown+=delta;
}

void ChannelPreview::setChosen(int row,bool selected) {
    if (row<0 || row>=count() || chosen(row)==selected) return;
    changeSelection(row,selected);
    emit dataChanged(index(row),index(row),{Chosen});
    emit selectionChanged();
}

void ChannelPreview::setAll(bool selected) {
    if (!count()) return;
    for (int i=0;i<count();++i) changeSelection(i,selected);
    emit dataChanged(index(0),index(count()-1),{Chosen});
    emit selectionChanged();
}
