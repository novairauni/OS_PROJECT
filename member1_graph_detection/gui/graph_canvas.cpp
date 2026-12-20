#include "graph_canvas.h"
#include <QGraphicsObject>
#include <QGraphicsPathItem>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QStyleOptionGraphicsItem>
#include <QMap>
#include <QLineF>
#include <QPolygonF>
#include <algorithm>
#include <QGraphicsPolygonItem>
#include <QGraphicsLineItem>
#include <QGraphicsSimpleTextItem>
#include <QFontMetrics>
#include <QResizeEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QWheelEvent>
#include <cmath>

namespace ds::graph {
namespace {
class NodeItem final : public QGraphicsObject {
public:
    NodeItem(bool process,int id,QString label,int count,bool highlighted,std::function<void(bool,int,QPointF)> moved,std::function<void(bool,int,QPointF)> moving)
        :process_(process),id_(id),label_(std::move(label)),count_(count),highlighted_(highlighted),moved_(std::move(moved)),moving_(std::move(moving)){setFlags(ItemIsMovable|ItemIsSelectable|ItemSendsGeometryChanges);setCacheMode(DeviceCoordinateCache);setZValue(2);setCursor(Qt::OpenHandCursor);setToolTip(label_);}
    QRectF body()const{return process_?QRectF(-56,-34,112,68):QRectF(-64,-34,128,68);}
    QRectF boundingRect()const override{return body().adjusted(-4,-4,4,4);}
    void paint(QPainter*p,const QStyleOptionGraphicsItem*,QWidget*)override{
        p->setRenderHint(QPainter::Antialiasing);
        QColor stroke=highlighted_?QColor("#fb7185"):QColor(process_?"#60a5fa":"#2dd4bf");if(isSelected())stroke=QColor("#fbbf24");
        p->setPen(QPen(stroke,highlighted_||isSelected()?3:2));p->setBrush(process_?QColor("#182d49"):QColor("#163b3a"));
        if(process_)p->drawEllipse(body());else p->drawRoundedRect(body(),12,12);
        const double textWidth=process_?90:112;
        QFont f=p->font();f.setBold(true);f.setPointSize(10);p->setFont(f);p->setPen(QColor("#f8fafc"));
        p->drawText(QRectF(-textWidth/2,-22,textWidth,22),Qt::AlignCenter,p->fontMetrics().elidedText(label_,Qt::ElideRight,int(textWidth)));
        f.setBold(false);f.setPointSize(8);p->setFont(f);p->setPen(QColor("#a9bfd7"));
        p->drawText(QRectF(-textWidth/2,2,textWidth,18),Qt::AlignCenter,process_?QString("Process P%1").arg(id_):QString(count_==1?"R%1 • %2 instance":"R%1 • %2 instances").arg(id_).arg(count_));
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent*e)override{setCursor(Qt::ClosedHandCursor);pressPos_=pos();QGraphicsObject::mousePressEvent(e);}
    // Only a real drag counts as a move (a plain click must not bump the model version or publish events).
    void mouseReleaseEvent(QGraphicsSceneMouseEvent*e)override{QGraphicsObject::mouseReleaseEvent(e);setCursor(Qt::OpenHandCursor);if(moved_&&pos()!=pressPos_)moved_(process_,id_,pos());}
    // Keep the edges attached while the node is being dragged.
    QVariant itemChange(GraphicsItemChange change,const QVariant&value)override{if(change==ItemPositionHasChanged&&moving_)moving_(process_,id_,pos());return QGraphicsObject::itemChange(change,value);}
private:bool process_;int id_;QString label_;int count_;bool highlighted_;std::function<void(bool,int,QPointF)> moved_;std::function<void(bool,int,QPointF)> moving_;QPointF pressPos_;
};
// Distance from a node's centre to its border along a unit direction (ellipse for processes, box for resources).
double borderDistance(bool process,QPointF u){const double ux=std::abs(u.x()),uy=std::abs(u.y());if(process)return 1.0/std::sqrt(ux*ux/(56.0*56.0)+uy*uy/(34.0*34.0)+1e-12);return std::min(64.0/std::max(ux,1e-6),34.0/std::max(uy,1e-6));}
struct EdgeVisual{QGraphicsItem*from;QGraphicsItem*to;bool fromProcess;bool paired;QGraphicsLineItem*line;QGraphicsPolygonItem*head;QGraphicsPathItem*chip;};
// Draw each edge from border to border and place its label on the line, at the first spot that is free.
void layoutEdges(const std::vector<EdgeVisual>&edges,const std::vector<QGraphicsItem*>&nodes){
    std::vector<QRectF> taken;for(auto*n:nodes)taken.push_back(n->sceneBoundingRect());
    for(const auto&e:edges){
        const QPointF a=e.from->pos(),b=e.to->pos();const double length=std::max(1.0,QLineF(a,b).length());const QPointF unit=(b-a)/length,normal(-unit.y(),unit.x());
        const QPointF shift=e.paired?normal*12:QPointF();
        const double startGap=borderDistance(e.fromProcess,unit)+4,endGap=borderDistance(!e.fromProcess,unit)+5;const bool visible=length>startGap+endGap+14;
        const QPointF start=a+unit*startGap+shift,end=b-unit*endGap+shift;
        e.line->setVisible(visible);e.head->setVisible(visible);e.chip->setVisible(visible);if(!visible)continue;
        const double s=11,angle=std::atan2(-unit.y(),unit.x());QPolygonF arrow;arrow<<end<<QPointF(end.x()-s*std::cos(angle-0.42),end.y()+s*std::sin(angle-0.42))<<QPointF(end.x()-s*std::cos(angle+0.42),end.y()+s*std::sin(angle+0.42));
        e.head->setPolygon(arrow);e.line->setLine(QLineF(start,end-unit*(s*0.8)));
    }
    // Second pass, when every line is known: keep each label on its own line, clear of nodes, other labels and other lines.
    for(const auto&e:edges){
        if(!e.line->isVisible())continue;
        const QRectF box=e.chip->boundingRect();const QPointF start=e.line->line().p1(),end=e.line->line().p2();QRectF best;double lowest=1e18;
        for(const double t:{0.34,0.5,0.66,0.42,0.58,0.26,0.74,0.18,0.82}){
            const QRectF r=box.translated(start+(end-start)*t-box.center()),padded=r.adjusted(-3,-3,3,3);double cost=0;
            for(const auto&o:taken){const QRectF x=padded.intersected(o);cost+=10*x.width()*x.height();}
            for(const auto&o:edges){if(o.line==e.line||!o.line->isVisible())continue;QPainterPath path(o.line->line().p1());path.lineTo(o.line->line().p2());if(path.intersects(r))cost+=100;}
            if(cost<lowest){lowest=cost;best=r;}if(cost<=0)break;
        }
        e.chip->setPos(best.topLeft()-box.topLeft());taken.push_back(best);
    }
}
QString nodeKey(bool process,int id){return QString(process?"P:":"R:")+QString::number(id);}
}
GraphCanvas::GraphCanvas(QWidget*p):QGraphicsView(p),scene_(new QGraphicsScene(this)){setScene(scene_);
 // D17: report canvas selection (node key "P:1" / "R:2", or empty) so it can drive the Inspector and Delete.
 connect(scene_,&QGraphicsScene::selectionChanged,this,[this]{QString key;const auto items=scene_->selectedItems();if(items.size()==1)key=items.front()->data(0).toString();emit selectionChanged(key);});setRenderHint(QPainter::Antialiasing);setDragMode(QGraphicsView::RubberBandDrag);setViewportUpdateMode(QGraphicsView::BoundingRectViewportUpdate);setBackgroundBrush(QColor("#0b1424"));setFrameShape(QFrame::NoFrame);setMinimumHeight(320);}
void GraphCanvas::setGraph(const GraphModel&m,const std::vector<std::string>&cycle,const std::vector<std::size_t>&edges){model_=m;highlighted_.clear();highlightedEdges_.clear();for(const auto&k:cycle)highlighted_.insert(QString::fromStdString(k));for(auto i:edges)highlightedEdges_.insert(static_cast<int>(i));rebuild();const auto count=m.processes.size()+m.resources.size();if(count!=fittedNodeCount_){fittedNodeCount_=count;shrinkToView();}}
// Show the whole graph when it is larger than the view; never enlarge it, and keep a zoom the user chose.
void GraphCanvas::shrinkToView(){if(userZoomed_||scene_->sceneRect().isEmpty())return;const QRectF area=scene_->sceneRect();const double k=std::min({1.0,(viewport()->width()-4)/area.width(),(viewport()->height()-4)/area.height()});if(k<=0.05)return;resetTransform();scale(k,k);zoom_=k;centerOn(area.center());}
void GraphCanvas::resizeEvent(QResizeEvent*e){QGraphicsView::resizeEvent(e);shrinkToView();}
void GraphCanvas::setNodeMovedCallback(std::function<void(bool,int,Point)>cb){movedCallback_=std::move(cb);}
void GraphCanvas::rebuild(){edgeUpdaters_.clear();scene_->clear();QMap<QString,QGraphicsItem*> nodes;
 // The canvas keeps its own model copy: update it on every move, otherwise the next redraw puts the node back.
 auto storePosition=[this](bool process,int id,QPointF p){if(process){for(auto&x:model_.processes)if(x.id==id)x.position={p.x(),p.y()};}else{for(auto&x:model_.resources)if(x.id==id)x.position={p.x(),p.y()};}};
 auto moving=[this,storePosition](bool process,int id,QPointF p){storePosition(process,id,p);for(auto&update:edgeUpdaters_)update();};
 auto moved=[this,storePosition](bool process,int id,QPointF p){storePosition(process,id,p);if(movedCallback_)movedCallback_(process,id,{p.x(),p.y()});scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40,-40,40,40));};
 for(const auto&p:model_.processes){QString key=nodeKey(true,p.id);auto*n=new NodeItem(true,p.id,QString::fromStdString(p.name),0,highlighted_.contains(key),moved,moving);n->setPos(p.position.x,p.position.y);n->setData(0,key);scene_->addItem(n);nodes[key]=n;}
 for(const auto&r:model_.resources){QString key=nodeKey(false,r.id);auto*n=new NodeItem(false,r.id,QString::fromStdString(r.name),r.instances,highlighted_.contains(key),moved,moving);n->setPos(r.position.x,r.position.y);n->setData(0,key);scene_->addItem(n);nodes[key]=n;}
 std::vector<EdgeVisual> visuals;
 for(std::size_t edgeIndex=0;edgeIndex<model_.edges.size();++edgeIndex){const auto&e=model_.edges[edgeIndex];const bool req=e.kind==EdgeKind::Request;QString from=nodeKey(req,e.processId),to=nodeKey(!req,e.resourceId);if(!nodes.contains(from)||!nodes.contains(to))continue;
  const bool hot=highlightedEdges_.contains(static_cast<int>(edgeIndex));const QColor color=hot?QColor("#fb7185"):QColor(req?"#fbbf24":"#60a5fa");
  auto*line=scene_->addLine(QLineF(),QPen(color,hot?2.8:2,req?Qt::DashLine:Qt::SolidLine));line->setZValue(1);auto*head=scene_->addPolygon(QPolygonF(),QPen(color),QBrush(color));head->setZValue(1);
  auto*text=new QGraphicsSimpleTextItem(QString("%1 \u00d7%2").arg(req?"Waits":"Holds").arg(e.quantity));QFont font=text->font();font.setPointSize(8);font.setBold(true);text->setFont(font);text->setBrush(color.lighter(125));
  QPainterPath shape;shape.addRoundedRect(text->boundingRect().adjusted(-7,-3,7,3),8,8);auto*chip=scene_->addPath(shape,QPen(color.darker(170),1),QBrush(QColor("#0f1c30")));chip->setZValue(3);text->setParentItem(chip);
  // An edge in each direction between the same two nodes: draw them side by side.
  const bool paired=std::any_of(model_.edges.begin(),model_.edges.end(),[&e](const GraphEdge&o){return o.kind!=e.kind&&o.processId==e.processId&&o.resourceId==e.resourceId;});
  visuals.push_back({nodes[from],nodes[to],req,paired,line,head,chip});}
 std::vector<QGraphicsItem*> nodeItems;for(auto*n:nodes)nodeItems.push_back(n);
 auto update=[visuals,nodeItems]{layoutEdges(visuals,nodeItems);};update();edgeUpdaters_.push_back(update);
 scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40,-40,40,40));if(scene_->sceneRect().isNull())scene_->setSceneRect(0,0,900,520);}
void GraphCanvas::zoomIn(){userZoomed_=true;scale(1.15,1.15);zoom_*=1.15;}void GraphCanvas::zoomOut(){userZoomed_=true;scale(1/1.15,1/1.15);zoom_/=1.15;}void GraphCanvas::resetZoom(){userZoomed_=true;resetTransform();zoom_=1.0;fitInView(scene_->sceneRect(),Qt::KeepAspectRatio);}
}
