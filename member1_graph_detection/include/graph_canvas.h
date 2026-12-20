#pragma once
#include "graph_model.h"
#include <QGraphicsView>
#include <QSet>
#include <functional>
#include <vector>
namespace ds::graph {
class GraphCanvas : public QGraphicsView {
    Q_OBJECT
public:
    explicit GraphCanvas(QWidget* parent=nullptr);
    void setGraph(const GraphModel& model,const std::vector<std::string>& highlightedCycle={},const std::vector<std::size_t>& highlightedEdges={});
    void setNodeMovedCallback(std::function<void(bool,int,Point)> callback);
    void zoomIn(); void zoomOut(); void resetZoom();
signals:
    void selectionChanged(QString key);
protected:
    void resizeEvent(QResizeEvent* event) override;
private:
    void rebuild();
    void shrinkToView();
    GraphModel model_;
    QSet<QString> highlighted_;
    QSet<int> highlightedEdges_;
    QGraphicsScene* scene_{};
    std::function<void(bool,int,Point)> movedCallback_;
    std::vector<std::function<void()>> edgeUpdaters_;
    double zoom_{1.0};
    bool userZoomed_{false};
    std::size_t fittedNodeCount_{0};
};
}
